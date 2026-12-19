/** @file
  RISC-V MM Communication 2 and 3 over the RPMI Management Mode service group.

  Copyright (c) 2016-2021, Arm Limited.
  Copyright (c) 2023, Intel Corporation, All rights reserved.<BR>
  Copyright (c) 2024, Rivos Inc, All rights reserved.<BR>
  Copyright (c) 2026, American Megatrends International LLC. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include <PiDxe.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/BaseRiscVSbiLib.h>
#include <Library/DebugLib.h>
#include <Library/DxeServicesTableLib.h>
#include <Library/DxeRiscvMpxy.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>
#include <Uefi/UefiBaseType.h>

#include <Protocol/MmCommunication2.h>
#include <Protocol/MmCommunication3.h>
#include <Guid/EventGroup.h>

#include "MmCommunicate.h"

STATIC RISCV_MM_MEM_REGION_DESCRIPTOR  mNsCommBuffMemRegion;
STATIC EFI_HANDLE                      mMmCommunicateHandle;
STATIC UINT32                          mMmMpxyChannelId;
STATIC EFI_EVENT                       mSetVirtualAddressMapEvent;

/**
  Find the unique RPMI MM channel visible to the normal domain.

  @param[out] ChannelId  The discovered MPXY channel ID.

  @retval EFI_SUCCESS     Exactly one RPMI MM channel was found.
  @retval EFI_NOT_FOUND   No RPMI MM channel was found.
  @retval EFI_NO_MAPPING  More than one RPMI MM channel was found.
  @retval Other           MPXY enumeration failed.
**/
STATIC
EFI_STATUS
FindMmChannel (
  OUT UINT32  *ChannelId
  )
{
  EFI_STATUS  Status;
  SBI_RET     Ret;
  UINTN       *ChannelList;
  UINTN       Capacity;
  UINTN       StartIndex;
  UINTN       Remaining;
  UINTN       Returned;
  UINTN       Index;
  UINT32      ProtocolId;
  UINT32      ServiceGroup;
  UINT32      Candidate;
  BOOLEAN     Found;

  // The library expands the UINT32 IDs following two count words to UINTN.
  // Its list API takes no capacity, so allow for a full shared-memory page.
  Ret = SbiCall (SBI_EXT_MPXY, SBI_EXT_MPXY_GET_SHMEM_SIZE, 0);
  if (Ret.Error != SBI_SUCCESS) {
    return TranslateError (Ret.Error);
  }

  Capacity = Ret.Value / sizeof (UINT32);
  if ((Capacity <= 2) || (Capacity > MAX_UINTN / sizeof (*ChannelList))) {
    return EFI_BAD_BUFFER_SIZE;
  }

  Capacity   -= 2;
  ChannelList = AllocatePool (Capacity * sizeof (*ChannelList));
  if (ChannelList == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  StartIndex = 0;
  Candidate  = 0;
  Found      = FALSE;
  do {
    Status = SbiMpxyGetChannelList (StartIndex, ChannelList, &Remaining, &Returned);
    if (EFI_ERROR (Status)) {
      goto Done;
    }

    if ((Returned > Capacity) ||
        (Returned > MAX_UINT32 - StartIndex) ||
        ((Returned == 0) && (Remaining != 0)))
    {
      Status = EFI_COMPROMISED_DATA;
      goto Done;
    }

    for (Index = 0; Index < Returned; Index++) {
      Status = SbiMpxyReadChannelAttrs (ChannelList[Index], MpxyChanAttrProtId, 1, &ProtocolId);
      if (EFI_ERROR (Status)) {
        goto Done;
      }

      if (ProtocolId != RPMI_MPXY_PROTOCOL_ID) {
        continue;
      }

      Status = SbiMpxyReadChannelAttrs (ChannelList[Index], RPMI_SERVICE_GROUP_ATTRIBUTE, 1, &ServiceGroup);
      if (EFI_ERROR (Status)) {
        goto Done;
      }

      if (ServiceGroup != RPMI_MM_SERVICE_GROUP_ID) {
        continue;
      }

      if (Found) {
        Status = EFI_NO_MAPPING;
        goto Done;
      }

      Candidate = (UINT32)ChannelList[Index];
      Found     = TRUE;
    }

    StartIndex += Returned;
  } while (Remaining != 0);

  Status = EFI_NOT_FOUND;
  if (Found) {
    *ChannelId = Candidate;
    Status     = EFI_SUCCESS;
  }

Done:
  FreePool (ChannelList);
  return Status;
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
  UINTN                         ReturnSize;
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

  // RPMI offsets are relative to the window advertised by MM_GET_ATTRIBUTES.
  CommunicateArgs.IpDataOffset = 0;
  CommunicateArgs.IpDataSize   = (UINT32)BufferSize;
  CommunicateArgs.OpDataOffset = 0;
  CommunicateArgs.OpDataSize   = (UINT32)mNsCommBuffMemRegion.Length;
  MmRespLen                    = 0;

  Status = SbiMpxySendMessage (
             mMmMpxyChannelId,
             RPMI_MM_COMMUNICATE,
             &CommunicateArgs,
             sizeof (CommunicateArgs),
             MpxyResponse,
             &MmRespLen
             );

  if (EFI_ERROR (Status)) {
    return Status;
  }

  if (MmRespLen != sizeof (CommunicateResp)) {
    return EFI_DEVICE_ERROR;
  }

  CopyMem (&CommunicateResp, MpxyResponse, sizeof (CommunicateResp));
  switch (CommunicateResp.Status) {
    case RPMI_STATUS_SUCCESS:
      break;
    case RPMI_STATUS_NOT_SUPPORTED:
      // MM_COMMUNICATE reached the Core, but no handler accepted this GUID.
      return EFI_NOT_FOUND;
    case RPMI_STATUS_INVALID_PARAMETER:
      return EFI_INVALID_PARAMETER;
    case RPMI_STATUS_INVALID_ADDRESS:
    case RPMI_STATUS_DENIED:
      return EFI_ACCESS_DENIED;
    default:
      return EFI_DEVICE_ERROR;
  }

  ReturnSize = CommunicateResp.RetDataSize;
  if (ReturnSize > CommunicateArgs.OpDataSize) {
    return EFI_COMPROMISED_DATA;
  }

  if (ReturnSize > CallerCapacity) {
    if (CommSize != NULL) {
      *CommSize = ReturnSize;
    }

    return EFI_BAD_BUFFER_SIZE;
  }

  if (ReturnSize == 0) {
    if (CommSize != NULL) {
      *CommSize = 0;
    }

    return EFI_SUCCESS;
  }

  if (ReturnSize < HeaderSize) {
    return EFI_COMPROMISED_DATA;
  }

  CommunicateHeader = (VOID *)(UINTN)mNsCommBuffMemRegion.VirtualBase;
  if (IsV3 != CompareGuid (&CommunicateHeader->HeaderGuid, &gEfiMmCommunicateHeaderV3Guid)) {
    return EFI_COMPROMISED_DATA;
  }

  if (IsV3) {
    CommunicateHeaderV3 = (VOID *)CommunicateHeader;
    if ((CommunicateHeaderV3->BufferSize < ReturnSize) ||
        (CommunicateHeaderV3->BufferSize > CallerCapacity) ||
        (CommunicateHeaderV3->MessageSize > CommunicateHeaderV3->BufferSize - HeaderSize))
    {
      return EFI_COMPROMISED_DATA;
    }
  } else if (CommunicateHeader->MessageLength > CallerCapacity - HeaderSize) {
    return EFI_COMPROMISED_DATA;
  }

  // A handler can shorten the reply without updating the legacy request header.
  CopyMem (CommBufferVirtual, CommunicateHeader, ReturnSize);
  if (!IsV3 || (ReturnSize != BufferSize)) {
    *MessageSize = ReturnSize - HeaderSize;
  }

  if (CommSize != NULL) {
    *CommSize = ReturnSize;
  }

  return EFI_SUCCESS;
}

/**
  Send a PI communication buffer using MM Communication 2.

  @param[in]     This                Protocol instance.
  @param[in,out] CommBufferPhysical  Physical address of the caller's buffer.
  @param[in,out] CommBufferVirtual   Virtual address of the caller's buffer.
  @param[in,out] CommSize            Buffer capacity on input, reply size on output.

  @return Status of the MM communication.
**/
STATIC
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

/**
  Send a PI version 3 communication buffer.

  @param[in]     This                Protocol instance.
  @param[in,out] CommBufferPhysical  Physical address of the caller's buffer.
  @param[in,out] CommBufferVirtual   Virtual address of the caller's buffer.

  @return Status of the MM communication.
**/
STATIC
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

/**
  Convert the CPU mapping of the shared window. RPMI continues to use physical addresses.

  @param[in] Event    Virtual address change event.
  @param[in] Context  Unused.
**/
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
  IN UINT32  ChannelId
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

  if ((RPMI_VERSION_MAJOR (MmVersion) != RPMI_VERSION_MAJOR (RPMI_MM_VERSION_1_0)) ||
      (MmVersion < RPMI_MM_VERSION_1_0))
  {
    DEBUG ((DEBUG_ERROR, "Incompatible RPMI MM version: 0x%x\n", MmVersion));
    return EFI_UNSUPPORTED;
  }

  MmShmemAddr = LShiftU64 (MmVersionArgs.ShmemAddrHigh, 32) | MmVersionArgs.ShmemAddrLow;
  if ((MmShmemAddr == 0) ||
      ((MmShmemAddr & EFI_PAGE_MASK) != 0) ||
      (MmVersionArgs.ShmemSize == 0) ||
      ((MmVersionArgs.ShmemSize & EFI_PAGE_MASK) != 0) ||
      (MmShmemAddr > MAX_UINTN - MmVersionArgs.ShmemSize))
  {
    return EFI_COMPROMISED_DATA;
  }

  mNsCommBuffMemRegion.PhysicalBase = MmShmemAddr;
  mNsCommBuffMemRegion.VirtualBase  = MmShmemAddr;
  mNsCommBuffMemRegion.Length       = MmVersionArgs.ShmemSize;
  DEBUG ((
    DEBUG_INFO,
    "RPMI MM: version=0x%x base=0x%lx size=0x%x\n",
    MmVersion,
    MmShmemAddr,
    MmVersionArgs.ShmemSize
    ));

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
  Status           = SbiMpxyLibInit ();
  if (EFI_ERROR (Status) && (Status != EFI_ALREADY_STARTED)) {
    return Status;
  }

  Status = FindMmChannel (&mMmMpxyChannelId);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "RPMI MM channel discovery failed: %r\n", Status));
    return Status;
  }

  DEBUG ((DEBUG_INFO, "RPMI MM: MPXY channel 0x%x\n", mMmMpxyChannelId));
  Status = SbiMpxyChannelOpen (mMmMpxyChannelId);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  // All service GUIDs use the discovered MM endpoint.
  Status = GetMmCompatibility (mMmMpxyChannelId);
  if (EFI_ERROR (Status)) {
    goto ReturnErrorStatus;
  }

  // The platform may already have reserved the SBI-provided buffer in GCD.
  CommBase   = mNsCommBuffMemRegion.PhysicalBase;
  CommLength = mNsCommBuffMemRegion.Length;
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
