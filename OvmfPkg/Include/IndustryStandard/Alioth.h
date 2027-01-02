/** @file
  Alioth VMM platform specific constants.

  Copyright (c) 2026, Google LLC. All rights reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#pragma once

#define ALIOTH_HOSTBRIDGE_VENDOR_ID      0x1AE0
#define ALIOTH_HOSTBRIDGE_DEVICE_ID      0x00C8
#define ALIOTH_ACPI_SHUTDOWN_IO_ADDRESS  0x0600
#define ALIOTH_ACPI_SHUTDOWN_VALUE       ((1 << 5) | (5 << 2))
#define ALIOTH_ACPI_RESET_IO_ADDRESS     0x0604
#define ALIOTH_ACPI_RESET_VALUE          0x72
#define ALIOTH_ACPI_TIMER_IO_ADDRESS     0x0608

#define ALIOTH_PCIE_MMIO_32_NON_PREF_BASE  0xA0000000
#define ALIOTH_PCIE_MMIO_32_NON_PREF_SIZE  0x20000000

#define ALIOTH_MMIO_32_BASE  0x80000000
#define ALIOTH_MMIO_32_SIZE  0x70000000
