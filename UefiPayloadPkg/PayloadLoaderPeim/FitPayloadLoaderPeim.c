/** @file
  FIT Load Image Support
Copyright (c) 2023, Intel Corporation. All rights reserved.<BR>
SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <PiPei.h>
#include <UniversalPayload/UniversalPayload.h>
#include <UniversalPayload/DeviceTree.h>
#include <Guid/UniversalPayloadBase.h>
#include <UniversalPayload/ExtraData.h>
#include <UniversalPayload/DeviceTree.h>
#include <Ppi/LoadFile.h>
#include <Library/PciHostBridgeLib.h>
#include <Protocol/DevicePath.h>
#include <Library/DebugLib.h>
#include <Library/HobLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/FdtLib.h>
#include <Library/PrintLib.h>
#include <Library/PeiServicesLib.h>
#include "FitLib.h"
#define STACK_SIZE  0x20000

CONST EFI_PEI_PPI_DESCRIPTOR  gReadyToPayloadSignalPpi = {
  (EFI_PEI_PPI_DESCRIPTOR_PPI | EFI_PEI_PPI_DESCRIPTOR_TERMINATE_LIST),
  &gUplReadyToPayloadPpiGuid,
  NULL
};

EFI_PEI_PPI_DESCRIPTOR  mEndOfPeiSignalPpi = {
  (EFI_PEI_PPI_DESCRIPTOR_PPI | EFI_PEI_PPI_DESCRIPTOR_TERMINATE_LIST),
  &gEfiEndOfPeiSignalPpiGuid,
  NULL
};

#if (FixedPcdGetBool (PcdHandOffFdtEnable) == 0)

/**
  Notify ReadyToPayLoad signal.
  @param[in] PeiServices       An indirect pointer to the EFI_PEI_SERVICES table published by the PEI Foundation.
  @param[in] NotifyDescriptor  Address of the notification descriptor data structure.
  @param[in] Ppi               Address of the PPI that was installed.
  @retval EFI_SUCCESS          Hobs data is discovered.
  @return Others               No Hobs data is discovered.
**/
EFI_STATUS
EFIAPI
EndOfPeiPpiNotifyCallback (
  IN EFI_PEI_SERVICES           **PeiServices,
  IN EFI_PEI_NOTIFY_DESCRIPTOR  *NotifyDescriptor,
  IN VOID                       *Ppi
  )
{
  EFI_STATUS  Status;

  //
  // Ready to Payload phase signal
  //
  Status = PeiServicesInstallPpi (&gReadyToPayloadSignalPpi);

  return Status;
}

EFI_PEI_NOTIFY_DESCRIPTOR  mEndOfPeiNotifyList[] = {
  {
    (EFI_PEI_PPI_DESCRIPTOR_NOTIFY_CALLBACK | EFI_PEI_PPI_DESCRIPTOR_TERMINATE_LIST),
    &gEfiEndOfPeiSignalPpiGuid,
    EndOfPeiPpiNotifyCallback
  }
};
#endif

/**
  Relocate the FIT payload image from its load address to PayloadBaseAddress.
  @param[in]  Context        The FIT image context pointer.
  @retval EFI_SUCCESS        The image is relocated.
  @retval EFI_LOAD_ERROR     A relocation record is invalid.
**/
STATIC
EFI_STATUS
RelocateFitImage (
  IN  FIT_IMAGE_CONTEXT  *Context
  )
{
  UINT8   *Record;
  UINT8   *Target;
  UINT64  Delta;
  UINT64  Offset;
  UINT64  Type;
  UINTN   Index;
  UINTN   RelocSize;

  //
  // Each record is a little-endian (offset, type) pair of machine words,
  // and may only modify the image code before the relocation records
  //
  Delta  = Context->PayloadBaseAddress - Context->PayloadLoadAddress;
  Record = (UINT8 *)(UINTN)(Context->PayloadBaseAddress + Context->RelocateTableOffset);
  for (Index = 0; Index < Context->RelocateTableCount; Index++) {
    if (Context->Machine == IMAGE_FILE_MACHINE_X64) {
      Offset  = ReadUnaligned64 ((UINT64 *)Record);
      Type    = ReadUnaligned64 ((UINT64 *)Record + 1);
      Record += 2 * sizeof (UINT64);
    } else {
      Offset  = ReadUnaligned32 ((UINT32 *)Record);
      Type    = ReadUnaligned32 ((UINT32 *)Record + 1);
      Record += 2 * sizeof (UINT32);
    }

    RelocSize = (Type == FIT_RELOC_X86_64) ? sizeof (UINT64) : sizeof (UINT32);
    if (((Type != FIT_RELOC_X86_32) && (Type != FIT_RELOC_X86_64)) ||
        (Context->RelocateTableOffset < RelocSize) || (Offset > Context->RelocateTableOffset - RelocSize))
    {
      DEBUG ((DEBUG_ERROR, "FIT relocation [%d] type %ld offset 0x%lx is invalid\n", Index, Type, Offset));
      return EFI_LOAD_ERROR;
    }

    Target = (UINT8 *)(UINTN)(Context->PayloadBaseAddress + Offset);
    if (RelocSize == sizeof (UINT64)) {
      WriteUnaligned64 ((UINT64 *)Target, ReadUnaligned64 ((UINT64 *)Target) + Delta);
    } else {
      WriteUnaligned32 ((UINT32 *)Target, ReadUnaligned32 ((UINT32 *)Target) + (UINT32)Delta);
    }
  }

  return EFI_SUCCESS;
}

/**
  The wrapper function of PeiLoadImageLoadImage().
  @param This            - Pointer to EFI_PEI_LOAD_FILE_PPI.
  @param FileHandle      - Pointer to the FFS file header of the image.
  @param ImageAddressArg - Pointer to PE/TE image.
  @param ImageSizeArg    - Size of PE/TE image.
  @param EntryPoint      - Pointer to entry point of specified image file for output.
  @param AuthenticationState - Pointer to attestation authentication state of image.
  @return Status of PeiLoadImageLoadImage().
**/
EFI_STATUS
EFIAPI
PeiLoadFileLoadPayload (
  IN     CONST EFI_PEI_LOAD_FILE_PPI  *This,
  IN     EFI_PEI_FILE_HANDLE          FileHandle,
  OUT    EFI_PHYSICAL_ADDRESS         *ImageAddressArg   OPTIONAL,
  OUT    UINT64                       *ImageSizeArg      OPTIONAL,
  OUT    EFI_PHYSICAL_ADDRESS         *EntryPoint,
  OUT    UINT32                       *AuthenticationState
  )
{
  EFI_STATUS              Status;
  FIT_IMAGE_CONTEXT       Context;
  UINTN                   Instance;
  VOID                    *Binary;
  UINT32                  FdtSize;
  VOID                    *FdtCopy;
  UNIVERSAL_PAYLOAD_BASE  *PayloadBase;
  UINTN                   Length;
  UINTN                   Align;
  VOID                    *Buffer;
  EFI_PHYSICAL_ADDRESS    FitCopy;

 #if (FixedPcdGetBool (PcdHandOffFdtEnable))
  VOID                           *BaseOfStack;
  VOID                           *TopOfStack;
  UNIVERSAL_PAYLOAD_DEVICE_TREE  *Fdt;
  VOID                           *Hob;

  Fdt = NULL;
 #endif

  Instance = 0;
  do {
    Status = PeiServicesFfsFindSectionData3 (EFI_SECTION_RAW, Instance++, FileHandle, &Binary, AuthenticationState);
    if (EFI_ERROR (Status)) {
      return Status;
    }

    //
    // libfdt needs an 8-byte aligned blob, and the data of a RAW section is
    // only 4-byte aligned. Parse an aligned copy of the FIT structure; the
    // image data is copied from the section later.
    //
    FdtSize = SwapBytes32 (ReadUnaligned32 ((UINT32 *)Binary + 1));
    if ((SwapBytes32 (ReadUnaligned32 ((UINT32 *)Binary)) != 0xD00DFEED) || (FdtSize < sizeof (FDT_HEADER))) {
      Status = EFI_NOT_FOUND;
      continue;
    }

    FdtCopy = AllocatePages (EFI_SIZE_TO_PAGES (FdtSize));
    if (FdtCopy == NULL) {
      return EFI_OUT_OF_RESOURCES;
    }

    CopyMem (FdtCopy, Binary, FdtSize);
    ZeroMem (&Context, sizeof (Context));
    Status = ParseFitImage (FdtCopy, &Context);
    FreePages (FdtCopy, EFI_SIZE_TO_PAGES (FdtSize));
    Context.ImageBase = (EFI_PHYSICAL_ADDRESS)(UINTN)Binary;
  } while (EFI_ERROR (Status));

  if (EFI_ERROR (Status)) {
    ASSERT_EFI_ERROR (Status);
    return Status;
  }

  DEBUG (
    (
     DEBUG_INFO,
     "FIT Payload File Base: 0x%08lx, File Size: 0x%08lX, Load: 0x%08lx, EntryPoint offset: 0x%08lx\n",
     Context.ImageBase,
     Context.PayloadSize,
     Context.PayloadLoadAddress,
     Context.PayloadEntryPoint
    )
    );

  //
  // Copy the FIT so that the image data is aligned as the FIT requires
  //
  Align  = MAX (Context.Align, EFI_PAGE_SIZE);
  Buffer = AllocatePages (EFI_SIZE_TO_PAGES ((UINTN)Context.PayloadSize + Align));
  if (Buffer == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  FitCopy = ALIGN_VALUE ((UINTN)Buffer + Context.PayloadEntryOffset, Align) - Context.PayloadEntryOffset;
  CopyMem ((VOID *)(UINTN)FitCopy, Binary, (UINTN)Context.PayloadSize);
  Context.PayloadBaseAddress = FitCopy + Context.PayloadEntryOffset;

  if (Context.HasLoadAddress && (Context.PayloadBaseAddress != Context.PayloadLoadAddress)) {
    if (Context.RelocateTableOffset == 0) {
      DEBUG ((DEBUG_ERROR, "FIT payload is not relocatable from its load address 0x%lx\n", Context.PayloadLoadAddress));
      return EFI_UNSUPPORTED;
    }

    Status = RelocateFitImage (&Context);
    if (EFI_ERROR (Status)) {
      return Status;
    }
  }

  // entry-start is an offset from the load address
  Context.PayloadEntryPoint += Context.PayloadBaseAddress;

  DEBUG (
    (
     DEBUG_INFO,
     "After Rebase Payload Image Base: 0x%08lx, EntryPoint: 0x%08lx\n",
     Context.PayloadBaseAddress,
     Context.PayloadEntryPoint
    )
    );

  Length      = sizeof (UNIVERSAL_PAYLOAD_BASE);
  PayloadBase = BuildGuidHob (
                  &gUniversalPayloadBaseGuid,
                  Length
                  );
  PayloadBase->Entry = FitCopy;

  *ImageAddressArg = FitCopy;
  *ImageSizeArg    = Context.PayloadSize;
  *EntryPoint      = Context.PayloadEntryPoint;

 #if (FixedPcdGetBool (PcdHandOffFdtEnable))

  Status = PeiServicesInstallPpi (&mEndOfPeiSignalPpi);
  ASSERT_EFI_ERROR (Status);

  Status = PeiServicesInstallPpi (&gReadyToPayloadSignalPpi);
  ASSERT_EFI_ERROR (Status);

  Hob = GetFirstGuidHob (&gUniversalPayloadDeviceTreeGuid);
  if (Hob != NULL) {
    Fdt =  (UNIVERSAL_PAYLOAD_DEVICE_TREE *)GET_GUID_HOB_DATA (Hob);
  }

  //
  // Allocate 128KB for the Stack
  //
  BaseOfStack = AllocatePages (EFI_SIZE_TO_PAGES (STACK_SIZE));
  ASSERT (BaseOfStack != NULL);

  //
  // Compute the top of the stack we were allocated. Pre-allocate a UINTN
  // for safety.
  //
  TopOfStack = (VOID *)((UINTN)BaseOfStack + EFI_SIZE_TO_PAGES (STACK_SIZE) * EFI_PAGE_SIZE - CPU_STACK_ALIGNMENT);
  TopOfStack = ALIGN_POINTER (TopOfStack, CPU_STACK_ALIGNMENT);

  //
  // Transfer the control to the entry point of UniveralPayloadEntry.
  //
  SwitchStack (
    (SWITCH_STACK_ENTRY_POINT)(UINTN)Context.PayloadEntryPoint,
    (VOID *)(Fdt->DeviceTreeAddress),
    NULL,
    TopOfStack
    );
 #else
  Status = PeiServicesNotifyPpi (&mEndOfPeiNotifyList[0]);
  ASSERT_EFI_ERROR (Status);
 #endif

  return EFI_SUCCESS;
}

EFI_PEI_LOAD_FILE_PPI  mPeiLoadFilePpi = {
  PeiLoadFileLoadPayload
};

EFI_PEI_PPI_DESCRIPTOR  gPpiLoadFilePpiList = {
  (EFI_PEI_PPI_DESCRIPTOR_PPI | EFI_PEI_PPI_DESCRIPTOR_TERMINATE_LIST),
  &gEfiPeiLoadFilePpiGuid,
  &mPeiLoadFilePpi
};

#if (FixedPcdGetBool (PcdHandOffFdtEnable))

/**
  Discover Hobs data and report data into a FDT.
  @param[in] PeiServices       An indirect pointer to the EFI_PEI_SERVICES table published by the PEI Foundation.
  @param[in] NotifyDescriptor  Address of the notification descriptor data structure.
  @param[in] Ppi               Address of the PPI that was installed.
  @retval EFI_SUCCESS          Hobs data is discovered.
  @return Others               No Hobs data is discovered.
**/
EFI_STATUS
EFIAPI
FdtPpiNotifyCallback (
  IN EFI_PEI_SERVICES           **PeiServices,
  IN EFI_PEI_NOTIFY_DESCRIPTOR  *NotifyDescriptor,
  IN VOID                       *Ppi
  );

EFI_PEI_NOTIFY_DESCRIPTOR  mReadyToPayloadNotifyList[] = {
  {
    (EFI_PEI_PPI_DESCRIPTOR_NOTIFY_CALLBACK | EFI_PEI_PPI_DESCRIPTOR_TERMINATE_LIST),
    &gUplReadyToPayloadPpiGuid,
    FdtPpiNotifyCallback
  }
};
#endif

/**
  It will build FDT for UPL consumed.
  @param[in] FdtBase         Address of the Fdt data.
  @retval EFI_SUCCESS        If it completed successfully.
  @retval Others             If it failed to build required FDT.
**/
EFI_STATUS
BuildFdtForUPL (
  IN     VOID  *FdtBase
  );

#if (FixedPcdGetBool (PcdHandOffFdtEnable))

/**
  Discover Hobs data and report data into a FDT.
  @param[in] PeiServices       An indirect pointer to the EFI_PEI_SERVICES table published by the PEI Foundation.
  @param[in] NotifyDescriptor  Address of the notification descriptor data structure.
  @param[in] Ppi               Address of the PPI that was installed.
  @retval EFI_SUCCESS          Hobs data is discovered.
  @return Others               No Hobs data is discovered.
**/
EFI_STATUS
EFIAPI
FdtPpiNotifyCallback (
  IN EFI_PEI_SERVICES           **PeiServices,
  IN EFI_PEI_NOTIFY_DESCRIPTOR  *NotifyDescriptor,
  IN VOID                       *Ppi
  )
{
  EFI_STATUS                     Status;
  UNIVERSAL_PAYLOAD_DEVICE_TREE  *Fdt;
  UINT32                         FdtSize;
  UINTN                          FdtPages;
  VOID                           *FdtBase;
  UINT32                         Data32;

  Fdt      = NULL;
  FdtSize  = PcdGet8 (PcdFDTPageSize) * EFI_PAGE_SIZE;
  FdtPages = EFI_SIZE_TO_PAGES (FdtSize);
  FdtBase  = AllocatePages (FdtPages);
  if (FdtBase == NULL) {
    DEBUG ((DEBUG_ERROR, "%a: AllocatePages failed\n", __func__));
    return EFI_NOT_FOUND;
  }

  Status = FdtCreateEmptyTree (FdtBase, (UINT32)FdtSize);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "%a: cannot create FDT\n", __func__));
  }

  // Set cell property of root node
  Data32 = CpuToFdt32 (2);
  Status = FdtSetProp (FdtBase, 0, "#address-cells", &Data32, sizeof (UINT32));
  Status = FdtSetProp (FdtBase, 0, "#size-cells", &Data32, sizeof (UINT32));

  Status = BuildFdtForUPL (FdtBase);
  ASSERT_EFI_ERROR (Status);

  DUMP_HEX (DEBUG_ERROR, 0, FdtBase, Fdt32ToCpu (((FDT_HEADER *)FdtBase)->TotalSize), "FDT DTB data: ");

  Fdt = BuildGuidHob (&gUniversalPayloadDeviceTreeGuid, sizeof (UNIVERSAL_PAYLOAD_DEVICE_TREE));
  if (Fdt == NULL) {
    DEBUG ((DEBUG_ERROR, "%a: Build FDT Hob failed\n", __func__));
    return EFI_NOT_FOUND;
  }

  DEBUG ((
    DEBUG_ERROR,
    "%a: fdt at 0x%x (size %d)\n",
    __func__,
    FdtBase,
    Fdt32ToCpu (((FDT_HEADER *)FdtBase)->TotalSize)
    ));

  Fdt->Header.Revision   = UNIVERSAL_PAYLOAD_DEVICE_TREE_REVISION;
  Fdt->Header.Length     = sizeof (UNIVERSAL_PAYLOAD_DEVICE_TREE);
  Fdt->DeviceTreeAddress = (UINT64)FdtBase;

  return Status;
}

#endif

/**
  Install Pei Load File PPI.
  @param  FileHandle  Handle of the file being invoked.
  @param  PeiServices Describes the list of possible PEI Services.
  @retval EFI_SUCCESS The entry point executes successfully.
  @retval Others      Some error occurs during the execution of this function.
**/
EFI_STATUS
EFIAPI
InitializeFitPayloadLoaderPeim (
  IN       EFI_PEI_FILE_HANDLE  FileHandle,
  IN CONST EFI_PEI_SERVICES     **PeiServices
  )
{
  EFI_STATUS  Status;

  Status = PeiServicesInstallPpi (&gPpiLoadFilePpiList);

 #if (FixedPcdGetBool (PcdHandOffFdtEnable))

  //
  // Build FDT in end of PEI notify callback.
  //
  Status = PeiServicesNotifyPpi (&mReadyToPayloadNotifyList[0]);
  ASSERT_EFI_ERROR (Status);
 #endif
  return Status;
}
