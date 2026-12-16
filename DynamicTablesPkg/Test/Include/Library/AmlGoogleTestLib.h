/** @file
  GoogleTest AML verification helper library.

  Copyright (c) 2026, Google LLC. All rights reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#pragma once

#include <Base.h>
#include <IndustryStandard/Acpi.h>

/**
  Retrieve the integer value of an AML Name object at the given ASL path.

  Parses the serialized ACPI definition block, locates the node at AslPath,
  and decodes its integer payload. Asserts via GoogleTest if the table cannot
  be parsed, the node is not found, or the node is not an integer Name object.

  @param[in]  Table    Pointer to the serialized ACPI DSDT/SSDT table.
  @param[in]  AslPath  Null-terminated ASL path to the AML Name object
                       (for example, "\\_SB_.PCI0._PXM").
  @param[out] Value    On success, receives the decoded 64-bit integer value.
**/
VOID
EFIAPI
GetAmlNameInteger (
  IN  CONST EFI_ACPI_DESCRIPTION_HEADER  *Table,
  IN  CONST CHAR8                        *AslPath,
  OUT       UINT64                       *Value
  );

/**
  Assert that an AML Name object at the given ASL path has the expected integer value.

  @param[in]  Table          Pointer to the serialized ACPI DSDT/SSDT table.
  @param[in]  AslPath        Null-terminated ASL path to the AML Name object
                             (for example, "\\_SB_.PCI0._PXM").
  @param[in]  ExpectedValue  Expected integer value of the named AML object.
**/
VOID
EFIAPI
ExpectAmlNameInteger (
  IN  CONST EFI_ACPI_DESCRIPTION_HEADER  *Table,
  IN  CONST CHAR8                        *AslPath,
  IN        UINT64                       ExpectedValue
  );

/**
  Assert that no AML node exists at the given ASL path.

  @param[in]  Table    Pointer to the serialized ACPI DSDT/SSDT table.
  @param[in]  AslPath  Null-terminated ASL path expected to be absent
                       (for example, "\\_SB_.PCI0._PXM").
**/
VOID
EFIAPI
ExpectAmlNodeAbsent (
  IN  CONST EFI_ACPI_DESCRIPTION_HEADER  *Table,
  IN  CONST CHAR8                        *AslPath
  );
