/** @file
  DXE Reset System Library Shutdown API implementation for OVMF.

  Copyright (C) 2020, Red Hat, Inc.
  Copyright (c) 2006 - 2019, Intel Corporation. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Base.h>                   // BIT13

#include <Library/BaseLib.h>        // CpuDeadLoop()
#include <Library/DebugLib.h>       // ASSERT()
#include <Library/IoLib.h>          // IoOr16()
#include <Library/PcdLib.h>         // PcdGet32()
#include <Library/ResetSystemLib.h> // ResetShutdown()
#include <OvmfPlatforms.h>          // PIIX4_PMBA_VALUE

#include "ResetSystemInternal.h"

STATIC UINT16  mAcpiPmBaseAddress;
STATIC UINT16  mAcpiHwReducedSleepCtl;
STATIC UINT16  mAcpiResetIoAddr;
STATIC UINT8   mAcpiResetValue;

EFI_STATUS
EFIAPI
DxeResetInit (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  UINT32  PlatformId;

  PlatformId = PcdGet32 (PcdOvmfPlatformId);
  switch (PlatformId) {
    case OvmfPlatformQemuI440fx:
      mAcpiPmBaseAddress = PIIX4_PMBA_VALUE;
      break;
    case OvmfPlatformQemuQ35:
      mAcpiPmBaseAddress = ICH9_PMBASE_VALUE;
      break;
    case OvmfPlatformCloudHv:
      mAcpiHwReducedSleepCtl = CLOUDHV_ACPI_SHUTDOWN_IO_ADDRESS;
      break;
    case OvmfPlatformAlioth:
      mAcpiHwReducedSleepCtl = ALIOTH_ACPI_SHUTDOWN_IO_ADDRESS;
      mAcpiResetIoAddr       = ALIOTH_ACPI_RESET_IO_ADDRESS;
      mAcpiResetValue        = ALIOTH_ACPI_RESET_VALUE;
      break;
    default:
      ASSERT (FALSE);
      CpuDeadLoop ();
      return EFI_UNSUPPORTED;
  }

  return EFI_SUCCESS;
}

/**
  Calling this function causes a system-wide reset.
**/
VOID
EFIAPI
ResetCold (
  VOID
  )
{
  if (mAcpiResetIoAddr != 0) {
    IoWrite8 (mAcpiResetIoAddr, mAcpiResetValue);
    CpuDeadLoop ();
  }

  InternalResetColdDefault ();
}

/**
  Calling this function causes a system-wide initialization.
**/
VOID
EFIAPI
ResetWarm (
  VOID
  )
{
  if (mAcpiResetIoAddr != 0) {
    IoWrite8 (mAcpiResetIoAddr, mAcpiResetValue);
    CpuDeadLoop ();
  }

  InternalResetWarmDefault ();
}

/**
  Calling this function causes the system to enter a power state equivalent
  to the ACPI G2/S5 or G3 states.

  System shutdown should not return, if it returns, it means the system does
  not support shut down reset.
**/
VOID
EFIAPI
ResetShutdown (
  VOID
  )
{
  if (mAcpiHwReducedSleepCtl) {
    IoWrite8 (mAcpiHwReducedSleepCtl, 5 << 2 | 1 << 5);
  } else {
    IoBitFieldWrite16 (mAcpiPmBaseAddress + 4, 10, 13, 0);
    IoOr16 (mAcpiPmBaseAddress + 4, BIT13);
  }

  CpuDeadLoop ();
}
