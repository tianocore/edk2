/** @file
  Base Reset System Library Shutdown API implementation for OVMF.

  Copyright (C) 2020, Red Hat, Inc.
  Copyright (c) 2006 - 2019, Intel Corporation. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Base.h>                   // BIT13

#include <Library/BaseLib.h>        // CpuDeadLoop()
#include <Library/DebugLib.h>       // ASSERT()
#include <Library/IoLib.h>          // IoOr16()
#include <Library/PciLib.h>         // PciRead16()
#include <Library/ResetSystemLib.h> // ResetShutdown()
#include <OvmfPlatforms.h>          // OVMF_HOSTBRIDGE_DID

#include "ResetSystemInternal.h"

/**
  Calling this function causes a system-wide reset.
**/
VOID
EFIAPI
ResetCold (
  VOID
  )
{
  if ((PciRead16 (OVMF_HOSTBRIDGE_DID) == ALIOTH_HOSTBRIDGE_DEVICE_ID) &&
      (PciRead16 (OVMF_HOSTBRIDGE_VID) == ALIOTH_HOSTBRIDGE_VENDOR_ID))
  {
    IoWrite8 (ALIOTH_ACPI_RESET_IO_ADDRESS, ALIOTH_ACPI_RESET_VALUE);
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
  if ((PciRead16 (OVMF_HOSTBRIDGE_DID) == ALIOTH_HOSTBRIDGE_DEVICE_ID) &&
      (PciRead16 (OVMF_HOSTBRIDGE_VID) == ALIOTH_HOSTBRIDGE_VENDOR_ID))
  {
    IoWrite8 (ALIOTH_ACPI_RESET_IO_ADDRESS, ALIOTH_ACPI_RESET_VALUE);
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
  UINT16  AcpiPmBaseAddress;
  UINT16  HostBridgeDevId;

  AcpiPmBaseAddress = 0;
  HostBridgeDevId   = PciRead16 (OVMF_HOSTBRIDGE_DID);
  if ((HostBridgeDevId == ALIOTH_HOSTBRIDGE_DEVICE_ID) &&
      (PciRead16 (OVMF_HOSTBRIDGE_VID) == ALIOTH_HOSTBRIDGE_VENDOR_ID))
  {
    IoWrite8 (ALIOTH_ACPI_SHUTDOWN_IO_ADDRESS, ALIOTH_ACPI_SHUTDOWN_VALUE);
    CpuDeadLoop ();
  }

  switch (HostBridgeDevId) {
    case INTEL_82441_DEVICE_ID:
      AcpiPmBaseAddress = PIIX4_PMBA_VALUE;
      break;
    case INTEL_Q35_MCH_DEVICE_ID:
      AcpiPmBaseAddress = ICH9_PMBASE_VALUE;
      break;
    case CLOUDHV_DEVICE_ID:
      IoWrite8 (CLOUDHV_ACPI_SHUTDOWN_IO_ADDRESS, 5 << 2 | 1 << 5);
      CpuDeadLoop ();
    default:
      ASSERT (FALSE);
      CpuDeadLoop ();
  }

  IoBitFieldWrite16 (AcpiPmBaseAddress + 4, 10, 13, 0);
  IoOr16 (AcpiPmBaseAddress + 4, BIT13);
  CpuDeadLoop ();
}
