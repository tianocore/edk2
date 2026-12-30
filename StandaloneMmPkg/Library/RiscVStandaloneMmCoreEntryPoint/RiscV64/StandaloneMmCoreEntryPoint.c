/** @file
  Entry point and RPMI request forwarding for the RISC-V Standalone MM Foundation.

Copyright (c) 2025, Rivos Inc<BR>
Copyright (c) 2026, American Megatrends International LLC.<BR>
SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include <PiMm.h>
#include <IndustryStandard/RiscVRpmiMm.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/MmRiscvMpxyLib.h>
#include <Library/StandaloneMmCoreEntryPoint.h>
#include <Protocol/MmCommunication.h>
#include <Protocol/RiscVMmCpuDriverEp.h>
#include "StandaloneMmCoreEntryPoint.h"

extern EFI_MM_SYSTEM_TABLE  gMmCoreMmst;

VOID                          *gHobList;
STATIC MM_COMM_BUFFER_STATUS  mCommunicationStatus;

/**
  Retrieve one complete normal request from the MM domain's Request Forward channel.

  @param[in]  ChannelId  Destination MPXY channel.
  @param[out] Message    Forwarded RPMI message.

  @retval EFI_SUCCESS           The message header and framing are valid.
  @retval EFI_COMPROMISED_DATA  The response is truncated, fragmented or malformed.
  @retval Others                MPXY or Request Forward failed.
**/
STATIC
EFI_STATUS
RetrieveRequest (
  IN  UINT32                            ChannelId,
  OUT RPMI_MM_REQFWD_RETRIEVE_RESPONSE  *Message
  )
{
  RPMI_REQFWD_RETRIEVE_REQUEST  Request;
  EFI_STATUS                    Status;
  UINTN                         Size;

  // The channel must fit the largest MM request in a single retrieval.
  Request.StartIndex = 0;
  while (TRUE) {
    Size   = sizeof (*Message);
    Status = MmMpxySendMessage (
               ChannelId,
               RPMI_REQFWD_RETRIEVE_CURRENT_MESSAGE,
               &Request,
               sizeof (Request),
               Message,
               &Size
               );
    if (EFI_ERROR (Status)) {
      return Status;
    }

    if (Size < sizeof (Message->Status)) {
      return EFI_COMPROMISED_DATA;
    }

    if (Message->Status != RPMI_STATUS_NO_DATA) {
      break;
    }

    CpuPause ();
  }

  if (Message->Status != RPMI_STATUS_SUCCESS) {
    return EFI_DEVICE_ERROR;
  }

  if ((Size < OFFSET_OF (RPMI_MM_REQFWD_RETRIEVE_RESPONSE, Request)) ||
      (Message->Remaining != 0) ||
      (Message->Returned != Size - OFFSET_OF (RPMI_MM_REQFWD_RETRIEVE_RESPONSE, Header)) ||
      (Message->Returned != sizeof (Message->Header) + Message->Header.DataLength) ||
      ((Message->Header.DataLength & 3) != 0) ||
      ((Message->Header.Flags & ~RPMI_MESSAGE_TRANSPORT_FLAG) != RPMI_MESSAGE_NORMAL_REQUEST))
  {
    return EFI_COMPROMISED_DATA;
  }

  return EFI_SUCCESS;
}

/**
  Dispatch an in-place MM_COMMUNICATE request through the fixed PI communication HOB.

  @param[in]  BootInfo        Platform memory layout.
  @param[in]  Request         Input and output windows relative to the shared memory.
  @param[in]  CpuDriverEntry  Registered MM CPU driver entry point.
  @param[out] ReturnSize      Number of bytes returned by the MM Core.

  @return RPMI status for the originating MM client.
**/
STATIC
INT32
MmCommunicate (
  IN  CONST RISCV_MM_BOOT_INFO              *BootInfo,
  IN  CONST RPMI_MM_COMMUNICATE_REQUEST     *Request,
  IN  EDKII_RISCV_MM_CPU_DRIVER_ENTRYPOINT  CpuDriverEntry,
  OUT UINT32                                *ReturnSize
  )
{
  CONST EFI_MM_COMMUNICATE_HEADER     *Header;
  CONST EFI_MM_COMMUNICATE_HEADER_V3  *HeaderV3;
  EFI_STATUS                          Status;

  *ReturnSize = 0;
  if ((Request->IpDataOffset != 0) ||
      (Request->OpDataOffset != 0) ||
      (Request->IpDataSize > BootInfo->MmNsCommBufSize) ||
      (Request->OpDataSize > BootInfo->MmNsCommBufSize))
  {
    return RPMI_STATUS_INVALID_ADDRESS;
  }

  // The Core can write the entire fixed buffer, not a caller-selected subrange.
  if ((Request->OpDataSize != BootInfo->MmNsCommBufSize) ||
      (Request->IpDataSize < OFFSET_OF (EFI_MM_COMMUNICATE_HEADER, Data)))
  {
    return RPMI_STATUS_INVALID_PARAMETER;
  }

  Header = (CONST VOID *)(UINTN)BootInfo->MmNsCommBufBase;
  if (CompareGuid (&Header->HeaderGuid, &gEfiMmCommunicateHeaderV3Guid)) {
    HeaderV3 = (CONST VOID *)Header;
    if ((Request->IpDataSize < sizeof (*HeaderV3)) ||
        (HeaderV3->BufferSize != Request->IpDataSize) ||
        (HeaderV3->MessageSize > Request->IpDataSize - sizeof (*HeaderV3)))
    {
      return RPMI_STATUS_INVALID_PARAMETER;
    }
  } else if (Header->MessageLength != Request->IpDataSize - OFFSET_OF (EFI_MM_COMMUNICATE_HEADER, Data)) {
    return RPMI_STATUS_INVALID_PARAMETER;
  }

  mCommunicationStatus.ReturnStatus      = EFI_NOT_READY;
  mCommunicationStatus.ReturnBufferSize  = 0;
  mCommunicationStatus.IsCommBufferValid = TRUE;

  // The sole MM CPU has logical index zero regardless of its physical hart ID.
  Status = CpuDriverEntry (RPMI_MM_COMMUNICATE, 0, BootInfo->MmNsCommBufBase);
  if (EFI_ERROR (Status) || mCommunicationStatus.IsCommBufferValid) {
    mCommunicationStatus.IsCommBufferValid = FALSE;
    return RPMI_STATUS_FAILED;
  }

  if (mCommunicationStatus.ReturnStatus == EFI_NOT_FOUND) {
    return RPMI_STATUS_NOT_SUPPORTED;
  }

  if ((mCommunicationStatus.ReturnStatus != EFI_SUCCESS) ||
      (mCommunicationStatus.ReturnBufferSize > Request->OpDataSize))
  {
    return RPMI_STATUS_FAILED;
  }

  *ReturnSize = (UINT32)mCommunicationStatus.ReturnBufferSize;
  return RPMI_STATUS_SUCCESS;
}

/**
  Build the acknowledgement for the original RPMI client.

  @param[in]  BootInfo        Platform memory layout.
  @param[in]  Message         Validated request frame.
  @param[in]  CpuDriverEntry  Registered MM CPU driver entry point.
  @param[out] Reply           Acknowledgement header and service-specific data.
**/
STATIC
VOID
ProcessRequest (
  IN  CONST RISCV_MM_BOOT_INFO                *BootInfo,
  IN  CONST RPMI_MM_REQFWD_RETRIEVE_RESPONSE  *Message,
  IN  EDKII_RISCV_MM_CPU_DRIVER_ENTRYPOINT    CpuDriverEntry,
  OUT RPMI_MM_REQFWD_COMPLETE_REQUEST         *Reply
  )
{
  RPMI_MM_GET_ATTRIBUTES_RESPONSE  *Attributes;
  RPMI_MM_COMMUNICATE_RESPONSE     *Communicate;

  // The acknowledgement echoes the original group, service and token.
  Reply->Header            = Message->Header;
  Reply->Header.Flags      = RPMI_MESSAGE_ACKNOWLEDGEMENT;
  Reply->Header.DataLength = sizeof (Reply->Data.Status);
  if (Message->Header.ServiceGroupId != RPMI_MM_SERVICE_GROUP_ID) {
    Reply->Data.Status = RPMI_STATUS_NOT_SUPPORTED;
    return;
  }

  switch (Message->Header.ServiceId) {
    case RPMI_MM_GET_ATTRIBUTES:
      if (Message->Header.DataLength != 0) {
        Reply->Data.Status = RPMI_STATUS_INVALID_PARAMETER;
        break;
      }

      Attributes                = &Reply->Data.Attributes;
      Reply->Header.DataLength  = sizeof (*Attributes);
      Attributes->Status        = RPMI_STATUS_SUCCESS;
      Attributes->MmVersion     = RPMI_MM_VERSION_1_0;
      Attributes->ShmemAddrLow  = (UINT32)BootInfo->MmNsCommBufBase;
      Attributes->ShmemAddrHigh = (UINT32)(BootInfo->MmNsCommBufBase >> 32);
      Attributes->ShmemSize     = (UINT32)BootInfo->MmNsCommBufSize;
      break;

    case RPMI_MM_COMMUNICATE:
      if (Message->Header.DataLength != sizeof (Message->Request)) {
        Reply->Data.Status = RPMI_STATUS_INVALID_PARAMETER;
        break;
      }

      Communicate              = &Reply->Data.Communicate;
      Reply->Header.DataLength = sizeof (*Communicate);
      Communicate->Status      = MmCommunicate (
                                   BootInfo,
                                   &Message->Request,
                                   CpuDriverEntry,
                                   &Communicate->RetDataSize
                                   );
      break;

    default:
      Reply->Data.Status = RPMI_STATUS_NOT_SUPPORTED;
      break;
  }
}

/**
  Service forwarded requests until the transport fails.

  @param[in] BootInfo        Platform memory layout and Request Forward channel.
  @param[in] CpuDriverEntry  Registered MM CPU driver entry point.

  @return The first transport or framing error.
**/
STATIC
EFI_STATUS
DelegatedEventLoop (
  IN CONST RISCV_MM_BOOT_INFO              *BootInfo,
  IN EDKII_RISCV_MM_CPU_DRIVER_ENTRYPOINT  CpuDriverEntry
  )
{
  EFI_STATUS                        Status;
  RPMI_MM_REQFWD_RETRIEVE_RESPONSE  Message;
  RPMI_MM_REQFWD_COMPLETE_REQUEST   Reply;
  RPMI_REQFWD_COMPLETE_RESPONSE     Completion;
  UINTN                             Size;

  // The first request starts MM. After COMPLETE, the next RETRIEVE yields
  // to the caller or services the next queued message.
  while (TRUE) {
    Status = RetrieveRequest (BootInfo->MpxyChannelId, &Message);
    if (EFI_ERROR (Status)) {
      return Status;
    }

    ProcessRequest (BootInfo, &Message, CpuDriverEntry, &Reply);
    Size   = sizeof (Completion);
    Status = MmMpxySendMessage (
               BootInfo->MpxyChannelId,
               RPMI_REQFWD_COMPLETE_CURRENT_MESSAGE,
               &Reply,
               sizeof (Reply.Header) + Reply.Header.DataLength,
               &Completion,
               &Size
               );
    if (EFI_ERROR (Status)) {
      return Status;
    }

    if ((Size != sizeof (Completion)) || (Completion.Status != RPMI_STATUS_SUCCESS)) {
      return EFI_DEVICE_ERROR;
    }
  }
}

/**
  Initialize the Standalone MM Foundation and process forwarded MM requests.

  @param[in] CpuId               Physical boot hart ID.
  @param[in] PayloadInfoAddress  Boot information supplied by the platform.
**/
VOID
EFIAPI
CModuleEntryPoint (
  IN UINT64  CpuId,
  IN VOID    *PayloadInfoAddress
  )
{
  CONST RISCV_MM_BOOT_INFO               *BootInfo;
  EFI_STATUS                             Status;
  EDKII_RISCV_MM_CPU_DRIVER_EP_PROTOCOL  *CpuDriver;

  BootInfo = PayloadInfoAddress;
  if ((BootInfo == NULL) || (BootInfo->NumCpus != 1) || (CpuId != BootInfo->CpuInfo.ProcessorId)) {
    DEBUG ((DEBUG_ERROR, "Invalid MM boot information for hart 0x%lx\n", CpuId));
    CpuDeadLoop ();
  }

  gHobList = CreateHobListFromBootInfo (BootInfo, &mCommunicationStatus);
  if (gHobList == NULL) {
    DEBUG ((DEBUG_ERROR, "Invalid MM memory layout or HOB allocation failure\n"));
    CpuDeadLoop ();
  }

  ProcessModuleEntryPointList (gHobList);

  Status = gMmCoreMmst.MmLocateProtocol (
                         &gEdkiiRiscVMmCpuDriverEpProtocolGuid,
                         NULL,
                         (VOID **)&CpuDriver
                         );
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "Failed to locate the MM CPU driver entry point: %r\n", Status));
    CpuDeadLoop ();
  }

  Status = MmMpxyInitialize ();
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "MM MPXY initialization failed: %r\n", Status));
    CpuDeadLoop ();
  }

  Status = MmMpxyCheckRpmiChannel (BootInfo->MpxyChannelId, RPMI_REQFWD_SERVICE_GROUP_ID);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "MM RPMI Request Forward channel check failed: %r\n", Status));
    CpuDeadLoop ();
  }

  DEBUG ((
    DEBUG_INFO,
    "MM RPMI: Request Forward channel=0x%x group=0x%x\n",
    BootInfo->MpxyChannelId,
    RPMI_REQFWD_SERVICE_GROUP_ID
    ));
  Status = DelegatedEventLoop (BootInfo, CpuDriver->MmCpuDriverEntryPoint);
  DEBUG ((DEBUG_ERROR, "MM RPMI request forwarding failed: %r\n", Status));
  CpuDeadLoop ();
}
