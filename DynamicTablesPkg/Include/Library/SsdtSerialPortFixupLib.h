/** @file
  Ssdt Serial Port Fixup Library

  Copyright (c) 2020, Arm Limited. All rights reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#pragma once

/** Build a serial port SSDT with the default OEM information.

  The table created by this function must be freed by FreeSsdtSerialPortTable ().

  @param [in]  AcpiTableInfo   Pointer to the ACPI table information. May be NULL.
  @param [in]  SerialPortInfo  Serial port to describe in the SSDT.
  @param [in]  Name            Name to give the serial port device. Must be a
                               NULL-terminated ASL NameString, e.g. "COM0"
                               or "DV15.COM0".
  @param [in]  Uid             UID of the serial port.
  @param [out] Table           On success, pointer to the generated SSDT.

  @retval EFI_SUCCESS            The SSDT was generated successfully.
  @retval EFI_INVALID_PARAMETER  A parameter or the serial port information is
                                 invalid.
  @retval EFI_NOT_FOUND          A required AML object was not found.
  @retval EFI_BUFFER_TOO_SMALL   An internal AML buffer is too small to process
                                 the template.
  @retval EFI_UNSUPPORTED        Updating the AML template would change a data
                                 node's
                                 type or the size of a fixed-width integer.
  @retval EFI_OUT_OF_RESOURCES   Could not allocate memory to build the SSDT.
**/
EFI_STATUS
EFIAPI
BuildSsdtSerialPortTable (
  IN  CONST CM_STD_OBJ_ACPI_TABLE_INFO       *AcpiTableInfo OPTIONAL,
  IN  CONST CM_ARCH_COMMON_SERIAL_PORT_INFO  *SerialPortInfo,
  IN  CONST CHAR8                            *Name,
  IN  CONST UINT64                           Uid,
  OUT       EFI_ACPI_DESCRIPTION_HEADER      **Table
  );

/** Build a serial port SSDT with OEM information from the Configuration Manager.

  The table created by this function must be freed by FreeSsdtSerialPortTable ().

  @param [in]  CfgMgrProtocol  Pointer to the Configuration Manager protocol.
  @param [in]  Generator       Pointer to the calling ACPI table generator.
  @param [in]  AcpiTableInfo   Pointer to the ACPI table information.
  @param [in]  SerialPortInfo  Serial port to describe in the SSDT.
  @param [in]  Name            Name to give the serial port device. Must be a
                               NULL-terminated ASL NameString, e.g. "COM0"
                               or "DV15.COM0".
  @param [in]  Uid             UID of the serial port.
  @param [out] Table           On success, pointer to the generated SSDT.

  @retval EFI_SUCCESS            The SSDT was generated successfully.
  @retval EFI_INVALID_PARAMETER  A parameter or the serial port information is
                                 invalid.
  @retval EFI_NOT_FOUND          The Configuration Manager information or a
                                 required AML object was not found.
  @retval EFI_BAD_BUFFER_SIZE    The buffer for the Configuration Manager
                                 information object is too small.
  @retval EFI_BUFFER_TOO_SMALL   An internal AML buffer is too small to process
                                 the template.
  @retval EFI_UNSUPPORTED        Updating the AML template would change a data
                                 node's type or the size of a fixed-width integer.
  @retval EFI_OUT_OF_RESOURCES   Could not allocate memory to build the SSDT.
  @retval Others                 The Configuration Manager returned another error.
**/
EFI_STATUS
EFIAPI
BuildSsdtSerialPortTableWithCmInfo (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  CfgMgrProtocol,
  IN  CONST ACPI_TABLE_GENERATOR                  *CONST  Generator,
  IN  CONST CM_STD_OBJ_ACPI_TABLE_INFO                    *AcpiTableInfo,
  IN  CONST CM_ARCH_COMMON_SERIAL_PORT_INFO               *SerialPortInfo,
  IN  CONST CHAR8                                         *Name,
  IN  CONST UINT64                                        Uid,
  OUT       EFI_ACPI_DESCRIPTION_HEADER                   **Table
  );

/** Free a serial port SSDT created by BuildSsdtSerialPortTable () or
    BuildSsdtSerialPortTableWithCmInfo ().

  @param [in] Table  Pointer to the SSDT to free. Must not be NULL.

  @retval EFI_SUCCESS  The table was freed.
**/
EFI_STATUS
EFIAPI
FreeSsdtSerialPortTable (
  IN EFI_ACPI_DESCRIPTION_HEADER  *Table
  );

/** Validate the Serial Port Information.

  @param [in]  SerialPortInfoTable    Table of CM_ARCH_COMMON_SERIAL_PORT_INFO.
  @param [in]  SerialPortCount        Count of SerialPort in the table.

  @retval EFI_SUCCESS             Success.
  @retval EFI_INVALID_PARAMETER   Invalid parameter.
**/
EFI_STATUS
EFIAPI
ValidateSerialPortInfo (
  IN  CONST CM_ARCH_COMMON_SERIAL_PORT_INFO  *SerialPortInfoTable,
  IN        UINT32                           SerialPortCount
  );

/** Validate the Serial Port Architecture Information.

  @param [in]  SerialPortInfoTable    Table of CM_ARCH_COMMON_SERIAL_PORT_INFO.

  @retval EFI_SUCCESS             Success.
  @retval EFI_INVALID_PARAMETER   Invalid parameter.
**/
EFI_STATUS
EFIAPI
ArchValidateSerialPortInfo (
  IN  CONST CM_ARCH_COMMON_SERIAL_PORT_INFO  *SerialPortInfo
  );
