/** @file
  RISC-V adaptation of ArmPkg's MM Communication 2/3 driver.
  The common buffer handling follows the ArmPkg base; SBI MPXY replaces
  Arm SMC/FF-A transport. Retained RISC-V port contributions are credited below.

  Copyright (c) 2016-2021, Arm Limited.
  Copyright (c) 2023, Intel Corporation, All rights reserved.<BR>
  Copyright (c) 2024, Rivos Inc, All rights reserved.<BR>
  Copyright (c) 2026, American Megatrends International LLC. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include <PiDxe.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/DxeServicesTableLib.h>
#include <Library/DxeRiscvMpxy.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>
#include <Uefi/UefiBaseType.h>

#include <Protocol/MmCommunication2.h>
#include <Protocol/MmCommunication3.h>
#include <Protocol/FdtClient.h>
#include <Guid/EventGroup.h>
#include <Guid/MmCommBuffer.h>

#include "MmCommunicate.h"

#define COMM_BUFFER_ATTRS  (EFI_MEMORY_WB | EFI_MEMORY_XP | EFI_MEMORY_RUNTIME)

//
// Address, Length of the pre-allocated buffer for communication with the secure
// world.
//
STATIC RISCV_SMM_MEM_REGION_DESCRIPTOR  mNsCommBuffMemRegion;

/**
      +------------------------+
      | MM_COMM_BUFFER_STATUS  |
      |                        <----+
      +------------------------+    |
      |                        +----+
Page 0|    CommBuffer Struct   |
      +------------------------+
      |                        |
      |                        |
      |    NS Comm Buffer      |
Page 1|..N                     |
      +------------------------+

  Steal one page from allocated MMCommBuffer and use it
  for MM_COMM_BUFFER
*/
//
// Handle to install the MM Communication Protocol
//
STATIC EFI_HANDLE             mMmCommunicateHandle;
STATIC MM_COMM_BUFFER         *mMmCommonBuffer;
STATIC MM_COMM_BUFFER_STATUS  *mCommunicationStatus;
STATIC UINT32                 mMmMpxyChannelId;
STATIC EFI_EVENT              mSetVirtualAddressMapEvent;

/**
  Retrieve the MM endpoint's MPXY channel ID from the device tree.

  The transport forwards communication headers unchanged. Service GUID dispatch
  belongs to MM Core, not to a platform-specific table in this driver.

  @param[in]  FdtClient   Pointer to the FDT client protocol.
  @param[out] ChannelId   Pointer to a variable that will receive the channel ID.

  @retval EFI_SUCCESS     The channel ID was found and returned successfully.
  @retval EFI_NOT_FOUND   No matching node or property was found in the device tree.
**/
STATIC
EFI_STATUS
EFIAPI
GetDtMmChannel (
  FDT_CLIENT_PROTOCOL  *FdtClient,
  OUT UINT32           *ChannelId
  )
{
  EFI_STATUS    Status;
  INT32         Node;
  CONST UINT32  *Reg;
  UINT32        RegSize;

  Status = FdtClient->FindCompatibleNode (FdtClient, "rpmi-mpxy-mm-domain", &Node);
  if (EFI_ERROR (Status)) {
    DEBUG (
      (
       DEBUG_WARN,
       "%a: No compatible DT node found\n",
       __func__
      )
      );
    return EFI_NOT_FOUND;
  }

  Status = FdtClient->GetNodeProperty (
                        FdtClient,
                        Node,
                        "riscv,sbi-mpxy-channel-id",
                        (CONST VOID **)&Reg,
                        &RegSize
                        );
  if (EFI_ERROR (Status)) {
    DEBUG (
      (
       DEBUG_WARN,
       "%a: No 'riscv,sbi-mpxy-channel-id' compatible DT node found\n",
       __func__
      )
      );
    return EFI_NOT_FOUND;
  }

  if (RegSize != sizeof (*Reg)) {
    return EFI_COMPROMISED_DATA;
  }

  *ChannelId = SwapBytes32 (Reg[0]);
  return EFI_SUCCESS;
}

/**
  Discover the MM endpoint used by the MM Communication protocol.

  @retval EFI_SUCCESS     The MM MPXY channel was discovered.
  @retval Other           FDT discovery failed.
**/
STATIC
EFI_STATUS
EFIAPI
InitializeMmChannel (
  VOID
  )
{
  EFI_STATUS           Status;
  FDT_CLIENT_PROTOCOL  *FdtClient;

  Status = gBS->LocateProtocol (
                  &gFdtClientProtocolGuid,
                  NULL,
                  (VOID **)&FdtClient
                  );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  return GetDtMmChannel (FdtClient, &mMmMpxyChannelId);
}

/**
  Communicates with a registered handler.

  This function provides a service to send and receive messages from a registered UEFI service.

  @param[in, out] CommBufferPhysical  Physical address of the MM communication buffer
  @param[in, out] CommBufferVirtual   Virtual address of the MM communication buffer
  @param[in, out] CommSize            The size of the data buffer being passed in. On input,
                                      when not omitted, the buffer should cover EFI_MM_COMMUNICATE_HEADER
                                      and the value of MessageLength field. On exit, the size
                                      of data being returned. Zero if the handler does not
                                      wish to reply with any data. This parameter is optional
                                      and may be NULL.

  @retval EFI_SUCCESS            The message was successfully posted.
  @retval EFI_INVALID_PARAMETER  CommBufferPhysical or CommBufferVirtual was NULL, or
                                 integer value pointed by CommSize does not cover
                                 EFI_MM_COMMUNICATE_HEADER and the value of MessageLength
                                 field.
  @retval EFI_BAD_BUFFER_SIZE    The buffer is too large for the MM implementation.
                                 If this error is returned, the MessageLength field
                                 in the CommBuffer header or the integer pointed by
                                 CommSize, are updated to reflect the maximum payload
                                 size the implementation can accommodate.
  @retval EFI_ACCESS_DENIED      The CommunicateBuffer parameter or CommSize parameter,
                                 if not omitted, are in address range that cannot be
                                 accessed by the MM environment.

**/
STATIC
EFI_STATUS
EFIAPI
MmCommunicationCommon (
  IN OUT VOID   *CommBufferPhysical,
  IN OUT VOID   *CommBufferVirtual,
  IN OUT UINTN  *CommSize OPTIONAL
  )
{
  EFI_MM_COMMUNICATE_HEADER     *CommunicateHeader;
  EFI_MM_COMMUNICATE_HEADER_V3  *CommunicateHeaderV3;
  RPMI_MM_COMMUNICATE_REQUEST   CommunicateArgs;
  RPMI_MM_COMMUNICATE_RESPONSE  CommunicateResp;
  UINT8                         MpxyResponse[MPXY_SHMEM_SIZE];
  EFI_STATUS                    Status;
  UINTN                         BufferSize;
  UINTN                         ReturnBufferSize;
  UINTN                         CallerCapacity;
  UINTN                         HeaderSize;
  UINTN                         *MessageSize;
  UINTN                         MmRespLen;
  BOOLEAN                       IsV3;

  if ((CommBufferVirtual == NULL) || (CommBufferPhysical == NULL)) {
    return EFI_INVALID_PARAMETER;
  }

  if (CommSize != NULL) {
    if ((*CommSize == 0) || (*CommSize > mNsCommBuffMemRegion.Length)) {
      *CommSize = mNsCommBuffMemRegion.Length;
      return EFI_BAD_BUFFER_SIZE;
    }

    if (*CommSize < OFFSET_OF (EFI_MM_COMMUNICATE_HEADER, Data)) {
      return EFI_INVALID_PARAMETER;
    }
  }

  CommunicateHeader = CommBufferVirtual;
  IsV3              = CompareGuid (&CommunicateHeader->HeaderGuid, &gEfiMmCommunicateHeaderV3Guid);
  if (IsV3) {
    HeaderSize = sizeof (EFI_MM_COMMUNICATE_HEADER_V3);
    if ((CommSize != NULL) && (*CommSize < HeaderSize)) {
      return EFI_INVALID_PARAMETER;
    }

    CommunicateHeaderV3 = CommBufferVirtual;
    BufferSize          = CommunicateHeaderV3->BufferSize;
    MessageSize         = (UINTN *)&CommunicateHeaderV3->MessageSize;
    if ((BufferSize < HeaderSize) || (*MessageSize > BufferSize - HeaderSize)) {
      return EFI_INVALID_PARAMETER;
    }
  } else {
    HeaderSize  = OFFSET_OF (EFI_MM_COMMUNICATE_HEADER, Data);
    MessageSize = &CommunicateHeader->MessageLength;
    if (*MessageSize > MAX_UINTN - HeaderSize) {
      return EFI_INVALID_PARAMETER;
    }

    BufferSize = HeaderSize + *MessageSize;
  }

  if ((*MessageSize == 0) || (BufferSize > mNsCommBuffMemRegion.Length)) {
    *MessageSize = mNsCommBuffMemRegion.Length - HeaderSize;
    return EFI_BAD_BUFFER_SIZE;
  }

  if ((CommSize != NULL) && (*CommSize < BufferSize)) {
    return EFI_INVALID_PARAMETER;
  }

  CallerCapacity = (CommSize == NULL) ? BufferSize : *CommSize;
  CopyMem ((VOID *)(UINTN)mNsCommBuffMemRegion.VirtualBase, CommBufferVirtual, BufferSize);

  // The local MM backend reserves page zero for the shared Core status.
  // RPMI offsets describe the actual payload and the available output window.
  CommunicateArgs.IpDataOffset            = EFI_PAGE_SIZE;
  CommunicateArgs.IpDataSize              = (UINT32)BufferSize;
  CommunicateArgs.OpDataOffset            = EFI_PAGE_SIZE;
  CommunicateArgs.OpDataSize              = (UINT32)mNsCommBuffMemRegion.Length;
  MmRespLen                               = 0;
  mCommunicationStatus->ReturnStatus      = EFI_NOT_READY;
  mCommunicationStatus->ReturnBufferSize  = 0;
  mCommunicationStatus->IsCommBufferValid = TRUE;
  Status                                  = SbiMpxySendMessage (
                                              mMmMpxyChannelId,
                                              RPMI_MM_COMMUNICATE,
                                              &CommunicateArgs,
                                              sizeof (CommunicateArgs),
                                              MpxyResponse,
                                              &MmRespLen
                                              );

  mCommunicationStatus->IsCommBufferValid = FALSE;
  if (EFI_ERROR (Status)) {
    return Status;
  }

  if (MmRespLen != sizeof (CommunicateResp)) {
    return EFI_DEVICE_ERROR;
  }

  CopyMem (&CommunicateResp, MpxyResponse, sizeof (CommunicateResp));
  ReturnBufferSize = mCommunicationStatus->ReturnBufferSize;
  if ((CommunicateResp.Status != RPMI_STATUS_SUCCESS) ||
      (ReturnBufferSize > CommunicateArgs.OpDataSize) ||
      (CommunicateResp.RetDataSize != ReturnBufferSize))
  {
    return EFI_DEVICE_ERROR;
  }

  switch (mCommunicationStatus->ReturnStatus) {
    case RISCV_SMM_RET_SUCCESS:
      break;
    case RISCV_SMM_RET_NOT_SUPPORTED:
      return EFI_UNSUPPORTED;
    case EFI_NOT_FOUND:
      // StandaloneMmCore reports this EFI status when no handler accepts the GUID.
      return EFI_NOT_FOUND;
    case RISCV_SMM_RET_INVALID_PARAMS:
      return EFI_INVALID_PARAMETER;
    case RISCV_SMM_RET_DENIED:
      return EFI_ACCESS_DENIED;
    case RISCV_SMM_RET_NO_MEMORY:
      return EFI_OUT_OF_RESOURCES;
    default:
      return EFI_DEVICE_ERROR;
  }

  if (ReturnBufferSize > CallerCapacity) {
    if (CommSize != NULL) {
      *CommSize = ReturnBufferSize;
    }

    return EFI_BAD_BUFFER_SIZE;
  }

  if (ReturnBufferSize == 0) {
    if (CommSize != NULL) {
      *CommSize = 0;
    }

    return EFI_SUCCESS;
  }

  if (ReturnBufferSize < HeaderSize) {
    return EFI_COMPROMISED_DATA;
  }

  CommunicateHeader = (VOID *)(UINTN)mNsCommBuffMemRegion.VirtualBase;
  if (IsV3 != CompareGuid (&CommunicateHeader->HeaderGuid, &gEfiMmCommunicateHeaderV3Guid)) {
    return EFI_COMPROMISED_DATA;
  }

  if (IsV3) {
    CommunicateHeaderV3 = (VOID *)CommunicateHeader;
    if ((CommunicateHeaderV3->BufferSize < ReturnBufferSize) ||
        (CommunicateHeaderV3->BufferSize > CallerCapacity) ||
        (CommunicateHeaderV3->MessageSize > CommunicateHeaderV3->BufferSize - HeaderSize))
    {
      return EFI_COMPROMISED_DATA;
    }
  } else if (CommunicateHeader->MessageLength > CallerCapacity - HeaderSize) {
    return EFI_COMPROMISED_DATA;
  }

  CopyMem (CommBufferVirtual, CommunicateHeader, ReturnBufferSize);
  if (!IsV3 || (ReturnBufferSize != BufferSize)) {
    *MessageSize = ReturnBufferSize - HeaderSize;
  }

  if (CommSize != NULL) {
    *CommSize = ReturnBufferSize;
  }

  return EFI_SUCCESS;
}

EFI_STATUS
EFIAPI
MmCommunication2Communicate (
  IN CONST EFI_MM_COMMUNICATION2_PROTOCOL  *This,
  IN OUT VOID                              *CommBufferPhysical,
  IN OUT VOID                              *CommBufferVirtual,
  IN OUT UINTN                             *CommSize OPTIONAL
  )
{
  return MmCommunicationCommon (CommBufferPhysical, CommBufferVirtual, CommSize);
}

EFI_STATUS
EFIAPI
MmCommunication3Communicate (
  IN CONST EFI_MM_COMMUNICATION3_PROTOCOL  *This,
  IN OUT VOID                              *CommBufferPhysical,
  IN OUT VOID                              *CommBufferVirtual
  )
{
  return MmCommunicationCommon (CommBufferPhysical, CommBufferVirtual, NULL);
}

//
// MM Communication Protocol instance
//
STATIC EFI_MM_COMMUNICATION2_PROTOCOL  mMmCommunication2 = {
  MmCommunication2Communicate
};

STATIC EFI_MM_COMMUNICATION3_PROTOCOL  mMmCommunication3 = {
  MmCommunication3Communicate
};

/** Convert only CPU virtual pointers; SBI and MM keep physical addresses. **/
STATIC
VOID
EFIAPI
NotifySetVirtualAddressMap (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  EFI_STATUS  Status;

  Status = gRT->ConvertPointer (0, (VOID **)&mNsCommBuffMemRegion.VirtualBase);
  ASSERT_EFI_ERROR (Status);
  Status = gRT->ConvertPointer (0, (VOID **)&mMmCommonBuffer);
  ASSERT_EFI_ERROR (Status);
  Status = gRT->ConvertPointer (0, (VOID **)&mCommunicationStatus);
  ASSERT_EFI_ERROR (Status);
}

/**
  Check MM compatibility with the given channel ID.

  This function retrieves the MM version and checks if it is compatible with the caller.
  It also initializes the memory region for the MM communication buffer.

  @param[in]  ChannelId    The channel ID used to communicate with the MM environment.

  @retval EFI_SUCCESS      The MM environment is compatible, and the memory region is initialized.
  @retval EFI_UNSUPPORTED  The MM version is not compatible.
  @retval Other            An error occurred during compatibility checking or initialization.
**/
STATIC
EFI_STATUS
GetMmCompatibility (
  UINT32  ChannelId
  )
{
  EFI_STATUS                       Status;
  UINT32                           MmVersion;
  UINT32                           Attributes[3];
  RPMI_MM_GET_ATTRIBUTES_RESPONSE  MmVersionArgs = { 0 };
  UINTN                            MmRespLen     = 0;
  UINT64                           MmShmemAddr;
  UINT8                            MpxyResponse[MPXY_SHMEM_SIZE];

  Status = SbiMpxyReadChannelAttrs (ChannelId, MpxyChanAttrProtId, 3, Attributes);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  if ((Attributes[0] != RPMI_MPXY_PROTOCOL_ID) ||
      (RPMI_VERSION_MAJOR (Attributes[1]) != 1) ||
      (Attributes[2] < sizeof (MmVersionArgs)) ||
      (Attributes[2] > sizeof (MpxyResponse)))
  {
    return EFI_UNSUPPORTED;
  }

  Status = SbiMpxyReadChannelAttrs (ChannelId, RPMI_SERVICE_GROUP_ATTRIBUTE, 2, Attributes);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  if ((Attributes[0] != RPMI_MM_SERVICE_GROUP_ID) ||
      (RPMI_VERSION_MAJOR (Attributes[1]) != 1))
  {
    return EFI_UNSUPPORTED;
  }

  DEBUG ((DEBUG_INFO, "MM RPMI: protocol=0 group=0x%x version=0x%x\n", Attributes[0], Attributes[1]));

  Status = SbiMpxySendMessage (
             ChannelId,
             RPMI_MM_GET_ATTRIBUTES,
             (VOID *)&MmVersionArgs,
             0,
             MpxyResponse,
             &MmRespLen
             );

  if (EFI_ERROR (Status)) {
    return Status;
  }

  if (MmRespLen != sizeof (MmVersionArgs)) {
    return EFI_DEVICE_ERROR;
  }

  CopyMem (&MmVersionArgs, MpxyResponse, sizeof (MmVersionArgs));
  if (MmVersionArgs.Status != RPMI_STATUS_SUCCESS) {
    return EFI_DEVICE_ERROR;
  }

  MmVersion = MmVersionArgs.MmVersion;

  if ((MM_MAJOR_VER (MmVersion) == MM_CALLER_MAJOR_VER) &&
      (MM_MINOR_VER (MmVersion) >= MM_CALLER_MINOR_VER))
  {
    DEBUG (
      (
       DEBUG_INFO,
       "MM Version: Major=0x%x, Minor=0x%x\n",
       MM_MAJOR_VER (MmVersion),
       MM_MINOR_VER (MmVersion)
      )
      );
  } else {
    DEBUG (
      (
       DEBUG_ERROR,
       "Incompatible MM Versions.\n Current Version: Major=0x%x, Minor=0x%x.\n Expected: Major=0x%x, Minor>=0x%x.\n",
       MM_MAJOR_VER (MmVersion),
       MM_MINOR_VER (MmVersion),
       MM_CALLER_MAJOR_VER,
       MM_CALLER_MINOR_VER
      )
      );
    return EFI_UNSUPPORTED;
  }

  // There are 2 different types of MM related Buffers. 1. Actual MM Shared buffer
  // 2. MmBuffer Status. Status buffer contains IsCommBufferValid flag which is set by
  // the caller and MM side receiver checks this flag befor consuming this buffer. We
  // carve out status buffer from overall.
  MmShmemAddr = ((UINT64)MmVersionArgs.ShmemAddrHigh) << 32 | (UINT64)MmVersionArgs.ShmemAddrLow;
  if ((MmShmemAddr == 0) || ((MmShmemAddr & EFI_PAGE_MASK) != 0) ||
      (MmVersionArgs.ShmemSize <= EFI_PAGE_SIZE) ||
      ((MmVersionArgs.ShmemSize & EFI_PAGE_MASK) != 0) ||
      (MmShmemAddr > MAX_UINTN - MmVersionArgs.ShmemSize))
  {
    return EFI_COMPROMISED_DATA;
  }

  mNsCommBuffMemRegion.PhysicalBase = MmShmemAddr + EFI_PAGE_SIZE;

  // During boot , Virtual and Physical are same
  mNsCommBuffMemRegion.VirtualBase = mNsCommBuffMemRegion.PhysicalBase;
  mNsCommBuffMemRegion.Length      = MmVersionArgs.ShmemSize - EFI_PAGE_SIZE;

  mMmCommonBuffer = (MM_COMM_BUFFER *)MmShmemAddr;

  mMmCommonBuffer->NumberOfPages          = EFI_SIZE_TO_PAGES (mNsCommBuffMemRegion.Length);
  mMmCommonBuffer->PhysicalStart          = mNsCommBuffMemRegion.VirtualBase;
  mMmCommonBuffer->Status                 = MmShmemAddr + sizeof (MM_COMM_BUFFER);
  mCommunicationStatus                    = (MM_COMM_BUFFER_STATUS *)mMmCommonBuffer->Status;
  mCommunicationStatus->IsCommBufferValid = 0;

  DEBUG ((DEBUG_INFO, "MmCommonBuffer=%x\n", MmShmemAddr));
  DEBUG ((DEBUG_INFO, "mNsCommBuffMemRegion.PhysicalBase=%x\n", mNsCommBuffMemRegion.PhysicalBase));

  return EFI_SUCCESS;
}

STATIC EFI_GUID *CONST  mGuidedEventGuid[] = {
  &gEfiEndOfDxeEventGroupGuid,
  &gEfiEventExitBootServicesGuid,
  &gEfiEventReadyToBootGuid,
};

STATIC EFI_EVENT  mGuidedEvent[ARRAY_SIZE (mGuidedEventGuid)];

/**
  Event notification that is fired when GUIDed Event Group is signaled.

  @param  Event                 The Event that is being processed, not used.
  @param  Context               Event Context, not used.

**/
STATIC
VOID
EFIAPI
MmGuidedEventNotify (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  EFI_MM_COMMUNICATE_HEADER  Header;
  UINTN                      Size;

  //
  // Use Guid to initialize EFI_SMM_COMMUNICATE_HEADER structure
  //
  CopyGuid (&Header.HeaderGuid, Context);
  Header.MessageLength = 1;
  Header.Data[0]       = 0;

  Size = sizeof (Header);
  MmCommunication2Communicate (&mMmCommunication2, &Header, &Header, &Size);
}

/**
  The Entry Point for MM Communication
  This function installs the MM communication protocol interface

  @param  ImageHandle    The firmware allocated handle for the EFI image.
  @param  SystemTable    A pointer to the EFI System Table.

  @retval EFI_SUCCESS    The entry point is executed successfully.
  @retval Other          Some error occurred when executing this entry point.

**/
EFI_STATUS
EFIAPI
MmCommunication2Initialize (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS                       Status;
  UINTN                            Index;
  EFI_GCD_MEMORY_SPACE_DESCRIPTOR  GcdDescriptor;
  EFI_PHYSICAL_ADDRESS             CommBase;
  UINT64                           CommLength;
  BOOLEAN                          AddedMemorySpace;

  AddedMemorySpace = FALSE;
  Status           = InitializeMmChannel ();
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = SbiMpxyLibInit ();
  if (EFI_ERROR (Status) && (Status != EFI_ALREADY_STARTED)) {
    return Status;
  }

  Status = SbiMpxyChannelOpen (mMmMpxyChannelId);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  // All service GUIDs use the discovered MM endpoint.
  Status = GetMmCompatibility (mMmMpxyChannelId);
  if (EFI_ERROR (Status)) {
    goto ReturnErrorStatus;
  }

  // For RiscV runtime mapping lifecycle, using the SBI-provided buffer
  // RISC-V's FDT reservation may already be in RAM GCD.
  CommBase   = mNsCommBuffMemRegion.PhysicalBase - EFI_PAGE_SIZE;
  CommLength = mNsCommBuffMemRegion.Length + EFI_PAGE_SIZE;
  Status     = gDS->GetMemorySpaceDescriptor (CommBase, &GcdDescriptor);
  if (EFI_ERROR (Status) || (GcdDescriptor.GcdMemoryType == EfiGcdMemoryTypeNonExistent)) {
    Status = gDS->AddMemorySpace (EfiGcdMemoryTypeReserved, CommBase, CommLength, COMM_BUFFER_ATTRS);
    if (EFI_ERROR (Status)) {
      goto ReturnErrorStatus;
    }

    AddedMemorySpace = TRUE;
  } else {
    if ((GcdDescriptor.BaseAddress > CommBase) ||
        (GcdDescriptor.Length < CommLength) ||
        (CommBase - GcdDescriptor.BaseAddress > GcdDescriptor.Length - CommLength) ||
        ((GcdDescriptor.GcdMemoryType != EfiGcdMemoryTypeReserved) &&
         (GcdDescriptor.GcdMemoryType != EfiGcdMemoryTypeSystemMemory)))
    {
      Status = EFI_COMPROMISED_DATA;
      goto ReturnErrorStatus;
    }

    if ((GcdDescriptor.Capabilities & COMM_BUFFER_ATTRS) != COMM_BUFFER_ATTRS) {
      Status = gDS->SetMemorySpaceCapabilities (
                      CommBase,
                      CommLength,
                      GcdDescriptor.Capabilities | COMM_BUFFER_ATTRS
                      );
      if (EFI_ERROR (Status)) {
        goto CleanAddedMemorySpace;
      }
    }
  }

  Status = gDS->SetMemorySpaceAttributes (CommBase, CommLength, COMM_BUFFER_ATTRS);
  if (EFI_ERROR (Status)) {
    goto CleanAddedMemorySpace;
  }

  Status = gBS->CreateEvent (
                  EVT_SIGNAL_VIRTUAL_ADDRESS_CHANGE,
                  TPL_NOTIFY,
                  NotifySetVirtualAddressMap,
                  NULL,
                  &mSetVirtualAddressMapEvent
                  );
  if (EFI_ERROR (Status)) {
    goto CleanAddedMemorySpace;
  }

  // Install both protocol versions atomically.
  Status = gBS->InstallMultipleProtocolInterfaces (
                  &mMmCommunicateHandle,
                  &gEfiMmCommunication2ProtocolGuid,
                  &mMmCommunication2,
                  &gEfiMmCommunication3ProtocolGuid,
                  &mMmCommunication3,
                  NULL
                  );
  if (EFI_ERROR (Status)) {
    DEBUG (
      (
       DEBUG_ERROR,
       "MmCommunicationInitialize: "
       "Failed to install MM communication protocol\n"
      )
      );
    goto CloseVirtualAddressEvent;
  }

  for (Index = 0; Index < ARRAY_SIZE (mGuidedEventGuid); Index++) {
    Status = gBS->CreateEventEx (
                    EVT_NOTIFY_SIGNAL,
                    TPL_CALLBACK,
                    MmGuidedEventNotify,
                    mGuidedEventGuid[Index],
                    mGuidedEventGuid[Index],
                    &mGuidedEvent[Index]
                    );
    ASSERT_EFI_ERROR (Status);
    if (EFI_ERROR (Status)) {
      while (Index-- > 0) {
        gBS->CloseEvent (mGuidedEvent[Index]);
      }

      goto UninstallProtocol;
    }
  }

  return EFI_SUCCESS;

UninstallProtocol:
  gBS->UninstallMultipleProtocolInterfaces (
         mMmCommunicateHandle,
         &gEfiMmCommunication2ProtocolGuid,
         &mMmCommunication2,
         &gEfiMmCommunication3ProtocolGuid,
         &mMmCommunication3,
         NULL
         );

CloseVirtualAddressEvent:
  gBS->CloseEvent (mSetVirtualAddressMapEvent);
  mSetVirtualAddressMapEvent = NULL;

CleanAddedMemorySpace:
  if (AddedMemorySpace) {
    gDS->RemoveMemorySpace (CommBase, CommLength);
  }

ReturnErrorStatus:
  SbiMpxyChannelClose (mMmMpxyChannelId);
  return Status;
}
