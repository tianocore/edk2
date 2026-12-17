/** @file
  Entry point to the Standalone MM Foundation on RISCV platforms

Copyright (c) 2025, Rivos Inc<BR>
Copyright (c) 2026, American Megatrends International LLC.<BR>
SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include <PiMm.h>

#include <Protocol/PiMmCpuDriverEp.h>
#include "StandaloneMmCoreEntryPoint.h"

#include <PiPei.h>
#include <Guid/MmramMemoryReserve.h>
#include <Guid/MpInformation.h>
#include <Guid/MmCommBuffer.h>

#include <Library/DebugLib.h>
#include <Library/HobLib.h>
#include <Library/BaseLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/SerialPortLib.h>
#include <Library/PcdLib.h>

#include <Library/MmRiscvMpxyLib.h>

extern EFI_MM_SYSTEM_TABLE  gMmCoreMmst;

/**
  Retrieve and print boot information provided by privileged firmware.

  This function extracts and logs the RISC-V SMM boot info structure passed by
  the secure firmware. It prints memory layout, communication buffer, and CPU topology.

  @param[in] PayloadInfoAddress  Address of the EFI_RISCV_SMM_PAYLOAD_INFO structure.

  @retval EFI_RISCV_SMM_PAYLOAD_INFO*   Pointer to parsed boot information if valid.
  @retval NULL                          If the input is NULL or NumCpus is not one.
**/
EFI_RISCV_SMM_PAYLOAD_INFO *
GetAndPrintBootinformation (
  IN VOID  *PayloadInfoAddress
  )
{
  EFI_RISCV_SMM_PAYLOAD_INFO  *BootInfo;

  SerialPortInitialize ();

  BootInfo = (EFI_RISCV_SMM_PAYLOAD_INFO *)PayloadInfoAddress;

  if (BootInfo == NULL) {
    DEBUG ((DEBUG_ERROR, "GetAndPrintBootinformation: PayloadInfoAddress is NULL\n"));
    return NULL;
  }

  // The boot ABI supplies one inline CPU record, not an array.
  if (BootInfo->NumCpus != 1) {
    DEBUG ((DEBUG_ERROR, "GetAndPrintBootinformation: Unsupported NumCpus %u\n", BootInfo->NumCpus));
    return NULL;
  }

  DEBUG ((DEBUG_INFO, "=== SMM Boot Info ===\n"));
  DEBUG ((DEBUG_INFO, "  NumMmMemRegions : 0x%x\n", BootInfo->NumMmMemRegions));
  DEBUG ((DEBUG_INFO, "  MmMemBase       : 0x%lx\n", BootInfo->MmMemBase));
  DEBUG ((DEBUG_INFO, "  MmMemLimit      : 0x%lx\n", BootInfo->MmMemLimit));
  DEBUG ((DEBUG_INFO, "  MmImageBase     : 0x%lx\n", BootInfo->MmImageBase));
  DEBUG ((DEBUG_INFO, "  MmStackBase     : 0x%lx\n", BootInfo->MmStackBase));
  DEBUG ((DEBUG_INFO, "  MmHeapBase      : 0x%lx\n", BootInfo->MmHeapBase));
  DEBUG ((DEBUG_INFO, "  MmNsCommBufBase : 0x%lx\n", BootInfo->MmNsCommBufBase));
  DEBUG ((DEBUG_INFO, "  MmImageSize     : 0x%x\n", BootInfo->MmImageSize));
  DEBUG ((DEBUG_INFO, "  MmPcpuStackSize : 0x%x\n", BootInfo->MmPcpuStackSize));
  DEBUG ((DEBUG_INFO, "  MmHeapSize      : 0x%x\n", BootInfo->MmHeapSize));
  DEBUG ((DEBUG_INFO, "  MmNsCommBufSize : 0x%x\n", BootInfo->MmNsCommBufSize));
  DEBUG ((DEBUG_INFO, "  NumCpus         : 0x%x\n", BootInfo->NumCpus));

  DEBUG ((
    DEBUG_INFO,
    "  CPU[%u] ProcessorId: 0x%lx, Package: %u, Core: %u\n",
    0,
    BootInfo->CpuInfo.ProcessorId,
    BootInfo->CpuInfo.Package,
    BootInfo->CpuInfo.Core
    ));

  return BootInfo;
}

/**
  Send a completion message to the host after MM handling completes.

  This function uses MPXY to send a completion response for the last forwarded
  message, indicating success or failure back to the host firmware.

  @param[in] ChannelId           MPXY communication channel.
  @param[in] EventCompleteArgs   Pointer to the completion response structure.

  @retval EFI_SUCCESS            Completion message successfully sent.
  @retval EFI_ACCESS_DENIED      Communication failed.
**/
EFI_STATUS
EFIAPI
SendMMComplete (
  IN UINTN                         ChannelId,
  IN RPMI_MM_COMMUNICATE_RESPONSE  *EventCompleteArgs
  )
{
  EFI_STATUS                        Status;
  UINTN                             SmmRespLen = sizeof (RPMI_MM_REQFWD_COMPLETE_RESPONSE);
  RPMI_MM_REQFWD_COMPLETE_RESPONSE  EventCompleteResp;

  Status = MmMpxySendMessage (
             ChannelId,
             RPMI_MM_REQFWD_COMPLETE,
             EventCompleteArgs,
             sizeof (*EventCompleteArgs),
             &EventCompleteResp,
             &SmmRespLen
             );

  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "SendMMComplete: MPXY communication failed - %r\n", Status));
    return Status;
  }

  if ((SmmRespLen != sizeof (EventCompleteResp)) ||
      (EventCompleteResp.Status != RPMI_STATUS_SUCCESS))
  {
    return EFI_DEVICE_ERROR;
  }

  return EFI_SUCCESS;
}

/**
  Retrieve an MM request through the local RPMI Request-Forward service group.

  This function sends a retrieve request and waits for a valid forwarded message
  to be placed in the shared buffer. It also ensures the message is structurally
  valid before allowing it to proceed.

  @param[in]  ChannelId     MPXY communication channel.
  @param[out] pReqFwdResp   Pointer to buffer where the forwarded response is stored.

  @retval EFI_SUCCESS           Message successfully retrieved and verified.
  @retval EFI_ACCESS_DENIED     MPXY communication failed.
  @retval EFI_COMPROMISED_DATA  Message contents failed verification.
**/
EFI_STATUS
EFIAPI
RetrieveReqFwdMessage (
  IN UINTN                              ChannelId,
  OUT RPMI_MM_REQFWD_RETRIEVE_RESPONSE  *pReqFwdResp
  )
{
  EFI_STATUS                        Status;
  UINTN                             SmmRespLen;
  RPMI_MM_REQFWD_RETRIEVE_REQUEST   ReqFwdCmd = {0};

  if (pReqFwdResp == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  SmmRespLen = sizeof (*pReqFwdResp);

  Status = MmMpxySendMessage (
             ChannelId,
             RPMI_MM_REQFWD_RETRIEVE,
             &ReqFwdCmd,
             sizeof (ReqFwdCmd),
             pReqFwdResp,
             &SmmRespLen
             );
  if (EFI_ERROR (Status) || (SmmRespLen == 0)) {
    DEBUG ((DEBUG_ERROR, "RetrieveReqFwdMessage: MPXY communication failed or empty response\n"));
    return EFI_NO_RESPONSE;
  }

  if ((SmmRespLen != sizeof (*pReqFwdResp)) ||
      (pReqFwdResp->Status != RPMI_STATUS_SUCCESS) ||
      (pReqFwdResp->Remaining != 0) ||
      (pReqFwdResp->Returned != sizeof (pReqFwdResp->Request)))
  {
    DEBUG ((DEBUG_ERROR, "RetrieveReqFwdMessage: Invalid RPMI response payload\n"));
    return EFI_NO_RESPONSE;
  }

  return EFI_SUCCESS;
}

/**
  Delegated MM event loop for processing forwarded messages.

  @param[in] CpuNumber            Logical MM CPU index handling the request.
  @param[in] ChannelId            MPXY communication channel.
  @param[in] CompletionMessage    Pointer to completion message structure.
  @param[in] CpuDriverEntryPoint  Function pointer to invoke MM service handler.
**/
STATIC
VOID
DelegatedEventLoop (
  IN UINTN                              CpuNumber,
  IN UINTN                              ChannelId,
  IN RPMI_MM_COMMUNICATE_RESPONSE       *CompletionMessage,
  IN EDKII_PI_MM_CPU_DRIVER_ENTRYPOINT  CpuDriverEntryPoint,
  IN MM_COMM_BUFFER_STATUS             *CommunicationStatus
  )
{
  EFI_STATUS                         Status;
  RPMI_MM_REQFWD_RETRIEVE_RESPONSE    ForwardedMsg;
  UINTN                              ReturnBufferSize;

  Status = SendMMComplete (ChannelId, CompletionMessage);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "Initial MM RPMI completion failed: %r\n", Status));
    CpuDeadLoop ();
  }

  while (TRUE) {
    Status = RetrieveReqFwdMessage (ChannelId, &ForwardedMsg);
    if (EFI_ERROR (Status)) {
      DEBUG ((DEBUG_ERROR, "Req Fwd Command Failed: %r\n", Status));
      CpuDeadLoop ();
    }

    Status                         = CpuDriverEntryPoint (0, CpuNumber, 0);
    CompletionMessage->Status      = EFI_ERROR (Status) ? RPMI_STATUS_FAILED : RPMI_STATUS_SUCCESS;
    CompletionMessage->RetDataSize = 0;
    if (!EFI_ERROR (Status)) {
      // Validate and marshal the same snapshot of the MM Core's result.
      ReturnBufferSize = CommunicationStatus->ReturnBufferSize;
      if (ReturnBufferSize > ForwardedMsg.Request.OpDataSize) {
        CompletionMessage->Status = RPMI_STATUS_FAILED;
      } else {
        CompletionMessage->RetDataSize = (UINT32)ReturnBufferSize;
      }
    }

    Status = SendMMComplete (ChannelId, CompletionMessage);
    if (EFI_ERROR (Status)) {
      DEBUG ((DEBUG_ERROR, "MM Complete Command Failed: %r\n", Status));
      CpuDeadLoop ();
    }
  }
}

/**
  Main entry point to the Standalone MM Foundation on RISC-V platforms.

  @param[in] CpuId                Physical boot hart ID.
  @param[in] PayloadInfoAddress  Address of payload boot information passed by firmware.
**/
VOID
EFIAPI
CModuleEntryPoint (
  IN UINT64  CpuId,
  IN VOID    *PayloadInfoAddress
  )
{
  EFI_RISCV_SMM_PAYLOAD_INFO          *BootInfo;
  VOID                                *HobStart;
  EFI_STATUS                          Status;
  RPMI_MM_COMMUNICATE_RESPONSE        *CompletionMessage;
  EDKII_PI_MM_CPU_DRIVER_ENTRYPOINT   CpuDriverEntryPoint;
  EDKII_PI_MM_CPU_DRIVER_EP_PROTOCOL  *PiMmCpuDriverEpProtocol;

  BootInfo = GetAndPrintBootinformation (PayloadInfoAddress);
  if (BootInfo == NULL) {
    DEBUG ((DEBUG_ERROR, "CModuleEntryPoint: Invalid boot info\n"));
    CpuDeadLoop ();
  }
  if (CpuId != BootInfo->CpuInfo.ProcessorId) {
    DEBUG ((DEBUG_ERROR, "CModuleEntryPoint: Unexpected MM hart 0x%lx\n", CpuId));
    CpuDeadLoop ();
  }

  CpuDriverEntryPoint = NULL;

  //
  // Create Hoblist based upon boot information passed by privileged software
  //
  HobStart = CreateHobListFromBootInfo (BootInfo);
  if (HobStart == NULL) {
    DEBUG ((DEBUG_ERROR, "CModuleEntryPoint: Invalid MM memory layout or HOB allocation failure\n"));
    CpuDeadLoop ();
  }

  //
  // Call the MM Core entry point
  //
  ProcessModuleEntryPointList (HobStart);

  //
  // Find out cpu driver entry point used in DelegatedEventLoop
  // to handle MMI request.
  //
  Status = gMmCoreMmst.MmLocateProtocol (
                         &gEdkiiPiMmCpuDriverEpProtocolGuid,
                         NULL,
                         (VOID **)&PiMmCpuDriverEpProtocol
                         );
  if (EFI_ERROR (Status)) {
    DEBUG ((
      DEBUG_ERROR,
      "Could not locate CPU MM handler: Runtime MM service will fail\n"
      ));
    // There is no valid event handler to enter when CPU driver lookup fails.
    CpuDeadLoop ();
  }

  CpuDriverEntryPoint = PiMmCpuDriverEpProtocol->PiMmCpuDriverEntryPoint;

  DEBUG ((DEBUG_INFO, "Shared Cpu Driver EP %p\n", CpuDriverEntryPoint));

  CompletionMessage = AllocateZeroPool (sizeof (*CompletionMessage));
  ASSERT (CompletionMessage != NULL);
  if (CompletionMessage == NULL) {
    CpuDeadLoop ();
  }

  Status = MmMpxyInitialize ();
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "MM MPXY initialization failed: %r\n", Status));
    CpuDeadLoop ();
  }

  Status = MmMpxyCheckRpmiChannel (BootInfo->MpxyChannelId, RPMI_MM_REQFWD_SERVICE_GROUP_ID);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "MM RPMI Request-Forward channel check failed: %r\n", Status));
    CpuDeadLoop ();
  }

  DEBUG ((DEBUG_INFO, "MM RPMI: protocol=0 Request-Forward group=0x%x\n", RPMI_MM_REQFWD_SERVICE_GROUP_ID));
  CompletionMessage->Status = RPMI_STATUS_SUCCESS;
  DelegatedEventLoop (
    0, // The single MM CPU has logical index 0, independent of its hart ID.
    BootInfo->MpxyChannelId,
    CompletionMessage,
    CpuDriverEntryPoint,
    (MM_COMM_BUFFER_STATUS *)(UINTN)(BootInfo->MmNsCommBufBase + sizeof (MM_COMM_BUFFER))
    );
  ASSERT (FALSE);
}
