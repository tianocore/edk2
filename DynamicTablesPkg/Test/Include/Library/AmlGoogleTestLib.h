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
  Assert that an AML Name object at the given ASL path has the expected ASCII string value.

  @param[in]  Table          Pointer to the serialized ACPI DSDT/SSDT table.
  @param[in]  AslPath        Null-terminated ASL path to the AML Name object
                             (for example, "\\_SB_.PCI0._HID").
  @param[in]  ExpectedValue  Expected null-terminated ASCII string value.
**/
VOID
EFIAPI
ExpectAmlNameString (
  IN  CONST EFI_ACPI_DESCRIPTION_HEADER  *Table,
  IN  CONST CHAR8                        *AslPath,
  IN  CONST CHAR8                        *ExpectedValue
  );

/**
  Assert that an AML Name object at the given ASL path holds a Package of integers
  matching ExpectedValues in order.

  @param[in]  Table           Pointer to the serialized ACPI DSDT/SSDT table.
  @param[in]  AslPath         Null-terminated ASL path to the AML Name object
                              (for example, "\\_SB_.PCI0._CID").
  @param[in]  ExpectedValues  Array of expected 64-bit integer package elements.
  @param[in]  ExpectedCount   Number of elements in ExpectedValues.
**/
VOID
EFIAPI
ExpectAmlNameIntegerPackage (
  IN  CONST EFI_ACPI_DESCRIPTION_HEADER  *Table,
  IN  CONST CHAR8                        *AslPath,
  IN  CONST UINT64                       *ExpectedValues,
  IN        UINT32                       ExpectedCount
  );

/**
  Assert that an AML node exists at the given ASL path.

  @param[in]  Table    Pointer to the serialized ACPI DSDT/SSDT table.
  @param[in]  AslPath  Null-terminated ASL path expected to be present
                       (for example, "\\_SB_.PCI0._OSC").
**/
VOID
EFIAPI
ExpectAmlNodePresent (
  IN  CONST EFI_ACPI_DESCRIPTION_HEADER  *Table,
  IN  CONST CHAR8                        *AslPath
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

/**
  Assert that an AML node subtree at AslPath contains a raw 16-byte buffer
  matching Guid (for example, an ASL ToUUID () buffer inside an _OSC method).

  @param[in]  Table    Pointer to the serialized ACPI DSDT/SSDT table.
  @param[in]  AslPath  Null-terminated ASL path to the AML subtree root
                       (for example, "\\_SB_.PCI0._OSC").
  @param[in]  Guid     Pointer to the expected 16-byte GUID.
**/
VOID
EFIAPI
ExpectAmlNodeContainsGuid (
  IN  CONST EFI_ACPI_DESCRIPTION_HEADER  *Table,
  IN  CONST CHAR8                        *AslPath,
  IN  CONST GUID                         *Guid
  );

/**
  Assert that an AML node subtree at AslPath does not contain a raw 16-byte
  buffer matching Guid.

  @param[in]  Table    Pointer to the serialized ACPI DSDT/SSDT table.
  @param[in]  AslPath  Null-terminated ASL path to the AML subtree root
                       (for example, "\\_SB_.PCI0._OSC").
  @param[in]  Guid     Pointer to the 16-byte GUID expected to be absent.
**/
VOID
EFIAPI
ExpectAmlNodeAbsentGuid (
  IN  CONST EFI_ACPI_DESCRIPTION_HEADER  *Table,
  IN  CONST CHAR8                        *AslPath,
  IN  CONST GUID                         *Guid
  );
