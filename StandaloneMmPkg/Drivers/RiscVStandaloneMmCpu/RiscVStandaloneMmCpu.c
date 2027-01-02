/** @file
  Register the MM Foundation and handle forwarded requests on a single RISC-V hart.

  Copyright (c) 2008 - 2009, Apple Inc. All rights reserved.<BR>
  Copyright (c) 2016 HP Development Company, L.P.<BR>
  Copyright (c) 2016 - 2021, Arm Limited. All rights reserved.<BR>
  Copyright (c) 2023, Ventana Micro System Inc. All rights reserved.<BR>
  Copyright (c) 2025, Rivos Inc. All rights reserved.<BR>
  Copyright (c) 2026, American Megatrends International LLC. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <PiMm.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Protocol/MmConfiguration.h>
#include <Protocol/RiscVMmCpuDriverEp.h>

STATIC EFI_MM_ENTRY_POINT                     mMmEntryPoint;
STATIC EFI_MM_CONFIGURATION_PROTOCOL          mMmConfig;
STATIC EDKII_RISCV_MM_CPU_DRIVER_EP_PROTOCOL  mCpuDriverEp;

/**
  Register the MM Foundation entry point.

  @param[in] This          MM Configuration Protocol instance.
  @param[in] MmEntryPoint  Entry point supplied by the MM Foundation.

  @retval EFI_SUCCESS            The entry point was registered.
  @retval EFI_INVALID_PARAMETER  This or MmEntryPoint is NULL.
**/
STATIC
EFI_STATUS
EFIAPI
RegisterMmEntry (
  IN CONST EFI_MM_CONFIGURATION_PROTOCOL  *This,
  IN EFI_MM_ENTRY_POINT                   MmEntryPoint
  )
{
  if ((This == NULL) || (MmEntryPoint == NULL)) {
    return EFI_INVALID_PARAMETER;
  }

  mMmEntryPoint = MmEntryPoint;
  return EFI_SUCCESS;
}

/**
  Enter the MM Foundation for a forwarded RISC-V MM request.

  @param[in] EventId         RPMI MM service ID.
  @param[in] CpuNumber       Logical CPU index, not the physical hart ID.
  @param[in] CommBufferAddr  Unused. The core uses the communication buffer HOB.

  @retval EFI_SUCCESS            The MM Foundation processed the entry.
  @retval EFI_INVALID_PARAMETER  The logical CPU index is not zero.
  @retval EFI_UNSUPPORTED        The Foundation has not registered its entry.
**/
STATIC
EFI_STATUS
EFIAPI
RiscVMmCpuDriverEntry (
  IN UINTN  EventId,
  IN UINTN  CpuNumber,
  IN UINTN  CommBufferAddr
  )
{
  EFI_MM_ENTRY_CONTEXT  EntryContext;

  if (CpuNumber != 0) {
    return EFI_INVALID_PARAMETER;
  }

  if (mMmEntryPoint == NULL) {
    return EFI_UNSUPPORTED;
  }

  DEBUG ((DEBUG_VERBOSE, "RISC-V MM event 0x%lx on CPU %u\n", EventId, CpuNumber));

  // The core copies this context into the MMST and dispatches the HOB buffer.
  ZeroMem (&EntryContext, sizeof (EntryContext));
  EntryContext.CurrentlyExecutingCpu = CpuNumber;
  EntryContext.NumberOfCpus          = 1;
  mMmEntryPoint (&EntryContext);
  return EFI_SUCCESS;
}

/**
  Publish the RISC-V CPU entry point and MM Configuration protocols.

  @param[in] ImageHandle  Handle of the driver image.
  @param[in] SystemTable  MM system table supplied by the MM core.

  @retval EFI_SUCCESS            Both protocols were installed.
  @retval EFI_INVALID_PARAMETER  SystemTable is NULL.
  @retval Others                 An MM protocol installation failed.
**/
EFI_STATUS
EFIAPI
RiscVStandaloneMmCpuInitialize (
  IN EFI_HANDLE           ImageHandle,
  IN EFI_MM_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_HANDLE  Handle;
  EFI_STATUS  Status;
  EFI_STATUS  UninstallStatus;

  if (SystemTable == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  mCpuDriverEp.MmCpuDriverEntryPoint = RiscVMmCpuDriverEntry;
  mMmConfig.RegisterMmEntry          = RegisterMmEntry;

  Handle = NULL;
  Status = SystemTable->MmInstallProtocolInterface (
                          &Handle,
                          &gEdkiiRiscVMmCpuDriverEpProtocolGuid,
                          EFI_NATIVE_INTERFACE,
                          &mCpuDriverEp
                          );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  // Publish configuration last: its notification marks MM operational.
  Status = SystemTable->MmInstallProtocolInterface (
                          &Handle,
                          &gEfiMmConfigurationProtocolGuid,
                          EFI_NATIVE_INTERFACE,
                          &mMmConfig
                          );
  if (EFI_ERROR (Status)) {
    UninstallStatus = SystemTable->MmUninstallProtocolInterface (
                                     Handle,
                                     &gEdkiiRiscVMmCpuDriverEpProtocolGuid,
                                     &mCpuDriverEp
                                     );
    if (EFI_ERROR (UninstallStatus)) {
      DEBUG ((DEBUG_ERROR, "%a: CPU entry point rollback failed: %r\n", __func__, UninstallStatus));
    }
  }

  return Status;
}
