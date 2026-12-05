/** @file
  Differentiated System Description Table (DSDT) for the RISC-V virt
  platform with dynamically generated ACPI tables.

  Every device is described by a generated SSDT (CPUs, the APLIC/PLIC, the
  UART, the PCIe host bridge), so the mandatory DSDT is an empty \_SB.

  Copyright (c) 2021 - 2022, ARM Ltd. All rights reserved.<BR>
  Copyright (c) Microsoft Corporation.<BR>
    SPDX-License-Identifier: BSD-2-Clause-Patent

**/

DefinitionBlock ("DsdtTable.aml", "DSDT", 2, "RVDYNT", "RV-VIRT ", 1) {
  Scope (_SB) {
  } // Scope (_SB)
}
