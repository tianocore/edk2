/** @file
  Configuration Manager for the RISC-V virt platform with dynamically
  generated ACPI tables.

  Copyright (c) 2021 - 2026, Arm Limited. All rights reserved.<BR>
  Copyright (c) Microsoft Corporation.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Glossary:
    - Cm or CM   - Configuration Manager
    - Obj or OBJ - Object
**/

#pragma once

///
/// C array containing the compiled AML template.
/// This symbol is defined in the auto generated C file
/// containing the AML bytecode array.
///
extern CHAR8  dsdt_aml_code[];

///
/// The configuration manager version.
///
#define CONFIGURATION_MANAGER_REVISION  CREATE_REVISION (1, 0)

///
/// The OEM ID written into every generated table.
///
#define CFG_MGR_OEM_ID  { 'R', 'V', 'D', 'Y', 'N', 'T' }

///
/// The number of ACPI tables in the table list (the upper bound; tables
/// whose hardware the Device Tree does not describe are dropped at run time).
///
#define PLAT_ACPI_TABLE_COUNT  12

///
/// A structure describing the platform configuration
/// manager repository information.
///
typedef struct PlatformRepositoryInfo {
  ///
  /// Configuration Manager Information.
  ///
  CM_STD_OBJ_CONFIGURATION_MANAGER_INFO           CmInfo;

  ///
  /// List of ACPI tables. KEY: the PCIe tables (MCFG, SSDT PCIe) are the
  /// last two entries so that dropping them keeps the list contiguous.
  ///
  CM_STD_OBJ_ACPI_TABLE_INFO                      CmAcpiTableList[PLAT_ACPI_TABLE_COUNT];

  ///
  /// The tables actually reported (CmAcpiTableList minus absent hardware).
  ///
  UINTN                                           AcpiTableCount;

  ///
  /// Power management profile information.
  ///
  CM_ARCH_COMMON_POWER_MANAGEMENT_PROFILE_INFO    PmProfileInfo;

  ///
  /// Dynamic platform repository.
  /// CmObj created by parsing the platform Device Tree are stored here.
  ///
  DYNAMIC_PLATFORM_REPOSITORY_INFO                *DynamicPlatformRepo;

  ///
  /// Base address of the FDT.
  ///
  VOID                                            *FdtBase;

  ///
  /// A handle to the FDT HwInfoParser.
  ///
  HW_INFO_PARSER_HANDLE                           FdtParserHandle;
} EDKII_PLATFORM_REPOSITORY_INFO;
