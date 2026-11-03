/** @file
  Common PPTT Table Generator support, for the architectures without a CPU
  interface object.

  Copyright (c) 2026, SiFive, Inc. All rights reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Glossary:
  - Cm or CM   - Configuration Manager
  - Obj or OBJ - Object
**/

// Module specific include files.
#include <AcpiTableGenerator.h>
#include <ConfigurationManagerObject.h>
#include <Protocol/ConfigurationManagerProtocol.h>

#include "PpttGenerator.h"

/** Get the ACPI Processor UID of the CPU interface objects.

  This architecture has no CPU interface object in the Configuration
  Manager, so the PPTT generator cannot describe its processors.

  @param [in]  CfgMgrProtocol    Pointer to the Configuration Manager Protocol
                                 Interface.
  @param [in]  Token             Token of the CPU interface object to get or
                                 CM_NULL_TOKEN to get all of them.
  @param [out] AcpiProcessorUid  ACPI Processor UID of the first CPU interface
                                 object found.
  @param [out] Count             Number of CPU interface objects found.

  @retval EFI_UNSUPPORTED  Not supported on this architecture.
**/
EFI_STATUS
EFIAPI
GetCpuInterfaceInfo (
  IN CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  CfgMgrProtocol,
  IN        CM_OBJECT_TOKEN                              Token,
  OUT       UINT32                                       *AcpiProcessorUid,
  OUT       UINT32                                       *Count
  )
{
  return EFI_UNSUPPORTED;
}
