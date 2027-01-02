/** @file
  Arm generic watchdog parser.

  Copyright (c) 2026, Arm Limited. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Reference(s):
  - linux/Documentation/devicetree/bindings/watchdog/arm,sbsa-gwdt.yaml
**/

#include <IndustryStandard/Acpi64.h>
#include <Library/BaseMemoryLib.h>
#include <Library/FdtLib.h>

#include "Arm/GenericTimer/ArmGenericWatchdogParser.h"
#include "CmObjectDescUtility.h"
#include "FdtHwInfoParser.h"

/** List of "compatible" property values for generic watchdog nodes.
*/
STATIC CONST COMPATIBILITY_STR  GenericWatchdogCompatibleStr[] = {
  { "arm,sbsa-gwdt" }
};

/** Generic watchdog compatibility information.
*/
STATIC CONST COMPATIBILITY_INFO  GenericWatchdogCompatibleInfo = {
  ARRAY_SIZE (GenericWatchdogCompatibleStr),
  GenericWatchdogCompatibleStr
};

/**
  Parse a generic watchdog node.

  @param [in]  Fdt           Pointer to a Flattened Device Tree (Fdt).
  @param [in]  WatchdogNode  Offset of the watchdog node.
  @param [out] WatchdogInfo  If success, contains the parsed watchdog
                             information.

  @retval EFI_SUCCESS             The function completed successfully.
  @retval EFI_NOT_STARTED         The watchdog is disabled for both secure and non-secure access.
  @retval EFI_ABORTED             An error occurred.
  @retval EFI_INVALID_PARAMETER   Invalid parameter.
**/
STATIC
EFI_STATUS
EFIAPI
GenericWatchdogNodeParser (
  IN  CONST VOID                          *Fdt,
  IN        INT32                         WatchdogNode,
  OUT       CM_ARM_GENERIC_WATCHDOG_INFO  *WatchdogInfo
  )
{
  EFI_STATUS    Status;
  CONST UINT32  *DecodedInterruptData;
  INT32         DecodedInterruptCells;

  if ((Fdt == NULL) || (WatchdogInfo == NULL)) {
    ASSERT (FALSE);
    return EFI_INVALID_PARAMETER;
  }

  ZeroMem (WatchdogInfo, sizeof (CM_ARM_GENERIC_WATCHDOG_INFO));

  if (!FdtNodeIsEnabled (Fdt, WatchdogNode, "status")) {
    if (!FdtNodeIsEnabled (Fdt, WatchdogNode, "secure-status")) {
      return EFI_NOT_STARTED;
    }

    WatchdogInfo->Flags = EFI_ACPI_6_4_GTDT_ARM_GENERIC_WATCHDOG_FLAG_SECURE_TIMER;
  }

  Status = FdtGetTranslatedReg (
             Fdt,
             WatchdogNode,
             0,
             &WatchdogInfo->ControlFrameAddress,
             NULL
             );
  if (EFI_ERROR (Status)) {
    ASSERT (FALSE);
    return Status;
  }

  Status = FdtGetTranslatedReg (
             Fdt,
             WatchdogNode,
             1,
             &WatchdogInfo->RefreshFrameAddress,
             NULL
             );
  if (EFI_ERROR (Status)) {
    ASSERT (FALSE);
    return Status;
  }

  Status = FdtResolveInterrupt (
             Fdt,
             WatchdogNode,
             0,
             &DecodedInterruptData,
             &DecodedInterruptCells
             );
  if (EFI_ERROR (Status)) {
    ASSERT (FALSE);
    return Status;
  }

  WatchdogInfo->TimerGSIV = FdtGetInterruptId (
                              DecodedInterruptData,
                              DecodedInterruptCells
                              );
  WatchdogInfo->Flags |= FdtGetInterruptFlags (
                           DecodedInterruptData,
                           DecodedInterruptCells
                           );

  return EFI_SUCCESS;
}

/**
  Parse platform generic watchdog information from the DT.

  This parser populates:
   - EArmObjPlatformGenericWatchdogInfo

  @param [in]  FdtParserHandle A handle to the parser instance.
  @param [in]  FdtBranch       When searching for DT node name, restrict
                               the search to this Device Tree branch.

  @retval EFI_SUCCESS             The function completed successfully.
  @retval EFI_ABORTED             An error occurred.
  @retval EFI_INVALID_PARAMETER   Invalid parameter.
  @retval EFI_NOT_FOUND           Not found.
  @retval EFI_UNSUPPORTED         Unsupported.
**/
EFI_STATUS
EFIAPI
ArmGenericWatchdogParser (
  IN  CONST FDT_HW_INFO_PARSER_HANDLE  FdtParserHandle,
  IN        INT32                      FdtBranch
  )
{
  EFI_STATUS                    Status;
  UINT32                        NodeCount;
  UINT32                        Index;
  INT32                         WatchdogNode;
  CM_ARM_GENERIC_WATCHDOG_INFO  WatchdogInfo;
  VOID                          *Fdt;

  if (FdtParserHandle == NULL) {
    ASSERT (FALSE);
    return EFI_INVALID_PARAMETER;
  }

  Fdt    = FdtParserHandle->Fdt;
  Status = FdtCountCompatNodeInBranch (
             Fdt,
             FdtBranch,
             &GenericWatchdogCompatibleInfo,
             &NodeCount
             );
  if (EFI_ERROR (Status)) {
    ASSERT (FALSE);
    return Status;
  }

  if (NodeCount == 0) {
    return EFI_NOT_FOUND;
  }

  WatchdogNode = FdtBranch;
  for (Index = 0; Index < NodeCount; Index++) {
    Status = FdtGetNextCompatNodeInBranch (
               Fdt,
               FdtBranch,
               &GenericWatchdogCompatibleInfo,
               &WatchdogNode
               );
    if (EFI_ERROR (Status)) {
      // Should have found the node.
      ASSERT (FALSE);
      if (Status == EFI_NOT_FOUND) {
        Status = EFI_ABORTED;
      }

      return Status;
    }

    Status = GenericWatchdogNodeParser (
               Fdt,
               WatchdogNode,
               &WatchdogInfo
               );
    if (Status == EFI_NOT_STARTED) {
      continue;
    }

    if (EFI_ERROR (Status)) {
      ASSERT (FALSE);
      if (Status == EFI_NOT_FOUND) {
        Status = EFI_ABORTED;
      }

      return Status;
    }

    Status = AddSingleCmObj (
               FdtParserHandle,
               CREATE_CM_ARM_OBJECT_ID (EArmObjPlatformGenericWatchdogInfo),
               &WatchdogInfo,
               sizeof (WatchdogInfo),
               NULL
               );
    if (EFI_ERROR (Status)) {
      return Status;
    }
  }

  return EFI_SUCCESS;
}
