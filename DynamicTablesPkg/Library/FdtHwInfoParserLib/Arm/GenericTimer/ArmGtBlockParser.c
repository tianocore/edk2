/** @file
  Arm generic timer block parser.

  Copyright (c) 2026, Arm Limited. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Reference(s):
  - linux/Documentation/devicetree/bindings/timer/arm,arch_timer_mmio.yaml
**/

#include <Library/BaseMemoryLib.h>
#include <Library/FdtLib.h>

#include "CmObjectDescUtility.h"
#include "FdtHwInfoParser.h"
#include "Arm/GenericTimer/ArmGtBlockParser.h"

#include <IndustryStandard/Acpi64.h>

/** List of "compatible" property values for generic timer block nodes.
*/
STATIC CONST COMPATIBILITY_STR  GTBlockCompatibleStr[] = {
  { "arm,armv7-timer-mem" }
};

/** Timer block compatibility information.
*/
STATIC CONST COMPATIBILITY_INFO  GTBlockCompatibleInfo = {
  ARRAY_SIZE (GTBlockCompatibleStr),
  GTBlockCompatibleStr
};

/**
  Parse a timer frame node.

  @param [in]  Fdt           Pointer to a Flattened Device Tree (Fdt).
  @param [in]  FrameNode     Offset of the timer frame node.
  @param [out] FrameInfo     If success, contains the parsed frame information.

  @retval EFI_SUCCESS             The function completed successfully.
  @retval EFI_ABORTED             An error occurred.
  @retval EFI_INVALID_PARAMETER   Invalid parameter.
**/
STATIC
EFI_STATUS
EFIAPI
GTBlockFrameNodeParser (
  IN  CONST VOID                             *Fdt,
  IN        INT32                            FrameNode,
  OUT       CM_ARM_GTBLOCK_TIMER_FRAME_INFO  *FrameInfo
  )
{
  EFI_STATUS    Status;
  CONST UINT32  *Data;
  CONST UINT32  *DecodedInterruptData;
  INT32         DecodedInterruptCells;
  INT32         DataSize;
  UINT64        BaseAddress;

  if ((Fdt == NULL) || (FrameInfo == NULL)) {
    ASSERT (FALSE);
    return EFI_INVALID_PARAMETER;
  }

  ZeroMem (FrameInfo, sizeof (CM_ARM_GTBLOCK_TIMER_FRAME_INFO));

  Data = FdtGetProp (Fdt, FrameNode, "frame-number", &DataSize);
  if ((Data == NULL) || (DataSize != sizeof (UINT32))) {
    ASSERT (FALSE);
    return EFI_ABORTED;
  }

  if (Fdt32ToCpu (*Data) >= 8) {
    ASSERT (FALSE);
    return EFI_ABORTED;
  }

  FrameInfo->FrameNumber = (UINT8)Fdt32ToCpu (*Data);

  Status = FdtGetTranslatedReg (Fdt, FrameNode, 0, &FrameInfo->PhysicalAddressCntBase, NULL);
  if (EFI_ERROR (Status)) {
    ASSERT (FALSE);
    return Status;
  }

  Status = FdtGetTranslatedReg (Fdt, FrameNode, 1, &BaseAddress, NULL);
  if (EFI_ERROR (Status) && (Status != EFI_NOT_FOUND)) {
    ASSERT (FALSE);
    return Status;
  } else if (Status == EFI_NOT_FOUND) {
    // CntEL0 is optional.
    BaseAddress = MAX_UINT64;
  }

  FrameInfo->PhysicalAddressCntEL0Base = BaseAddress;

  Status = FdtResolveInterrupt (
             Fdt,
             FrameNode,
             0,
             &DecodedInterruptData,
             &DecodedInterruptCells
             );
  if (EFI_ERROR (Status)) {
    ASSERT (FALSE);
    return Status;
  }

  FrameInfo->PhysicalTimerGSIV  = FdtGetInterruptId (DecodedInterruptData, DecodedInterruptCells);
  FrameInfo->PhysicalTimerFlags = FdtGetInterruptFlags (DecodedInterruptData, DecodedInterruptCells);

  Status = FdtResolveInterrupt (
             Fdt,
             FrameNode,
             1,
             &DecodedInterruptData,
             &DecodedInterruptCells
             );
  if (EFI_ERROR (Status) && (Status != EFI_NOT_FOUND)) {
    ASSERT (FALSE);
    return Status;
  } else if (Status == EFI_SUCCESS) {
    // Virtual timer interrupt is optional.
    FrameInfo->VirtualTimerGSIV  = FdtGetInterruptId (DecodedInterruptData, DecodedInterruptCells);
    FrameInfo->VirtualTimerFlags = FdtGetInterruptFlags (DecodedInterruptData, DecodedInterruptCells);
  }

  return EFI_SUCCESS;
}

/**
  Parse a timer block node and add the resulting CM objects.

  @param [in]  FdtParserHandle A handle to the parser instance.
  @param [in]  GTBlockNode     Offset of the timer block node.

  @retval EFI_SUCCESS             The function completed successfully.
  @retval EFI_ABORTED             An error occurred.
  @retval EFI_INVALID_PARAMETER   Invalid parameter.
  @retval EFI_OUT_OF_RESOURCES    A memory allocation has failed.
**/
STATIC
EFI_STATUS
EFIAPI
GTBlockNodeParser (
  IN  CONST FDT_HW_INFO_PARSER_HANDLE  FdtParserHandle,
  IN        INT32                      GTBlockNode
  )
{
  EFI_STATUS                       Status;
  CM_ARM_GTBLOCK_INFO              GTBlockInfo;
  CM_ARM_GTBLOCK_TIMER_FRAME_INFO  FrameInfoArray[8];
  CM_OBJECT_TOKEN                  FrameToken;
  UINT32                           FrameCount;
  BOOLEAN                          AlwaysOn;
  BOOLEAN                          BlockEnabled;
  BOOLEAN                          BlockSecureEnabled;
  BOOLEAN                          FrameEnabled;
  UINT32                           Index;
  INT32                            FrameNode;
  VOID                             *Fdt;

  if (FdtParserHandle == NULL) {
    ASSERT (FALSE);
    return EFI_INVALID_PARAMETER;
  }

  Fdt                = FdtParserHandle->Fdt;
  BlockEnabled       = FdtNodeIsEnabled (Fdt, GTBlockNode, "status");
  BlockSecureEnabled = FdtNodeIsEnabled (Fdt, GTBlockNode, "secure-status");
  if (!BlockEnabled && !BlockSecureEnabled) {
    return EFI_SUCCESS;
  }

  ZeroMem (&GTBlockInfo, sizeof (CM_ARM_GTBLOCK_INFO));

  Status = FdtGetTranslatedReg (
             Fdt,
             GTBlockNode,
             0,
             &GTBlockInfo.GTBlockPhysicalAddress,
             NULL
             );
  if (EFI_ERROR (Status)) {
    ASSERT (FALSE);
    return Status;
  }

  AlwaysOn   = FdtNodeHasProperty (Fdt, GTBlockNode, "always-on");
  FrameCount = 0;
  FdtForEachSubnode (FrameNode, Fdt, GTBlockNode) {
    FrameEnabled = BlockEnabled && FdtNodeIsEnabled (Fdt, FrameNode, "status");
    if (!FrameEnabled && !(BlockSecureEnabled && FdtNodeIsEnabled (Fdt, FrameNode, "secure-status"))) {
      continue;
    }

    if (FrameCount >= ARRAY_SIZE (FrameInfoArray)) {
      return EFI_ABORTED;
    }

    Status = GTBlockFrameNodeParser (
               Fdt,
               FrameNode,
               &FrameInfoArray[FrameCount]
               );
    if (EFI_ERROR (Status)) {
      ASSERT (FALSE);
      return Status;
    }

    for (Index = 0; Index < FrameCount; Index++) {
      if (FrameInfoArray[Index].FrameNumber == FrameInfoArray[FrameCount].FrameNumber) {
        return EFI_ABORTED;
      }
    }

    if (!FrameEnabled) {
      FrameInfoArray[FrameCount].CommonFlags |= EFI_ACPI_6_4_GTDT_GT_BLOCK_COMMON_FLAG_SECURE_TIMER;
    }

    if (AlwaysOn) {
      FrameInfoArray[FrameCount].CommonFlags |= EFI_ACPI_6_4_GTDT_GT_BLOCK_COMMON_FLAG_ALWAYS_ON_CAPABILITY;
    }

    FrameCount++;
  }

  if (FrameCount == 0) {
    return EFI_SUCCESS;
  }

  Status = AddSingleCmObjArray (
             FdtParserHandle,
             CREATE_CM_ARM_OBJECT_ID (EArmObjGTBlockTimerFrameInfo),
             FrameInfoArray,
             sizeof (CM_ARM_GTBLOCK_TIMER_FRAME_INFO) * FrameCount,
             FrameCount,
             &FrameToken
             );
  if (EFI_ERROR (Status)) {
    ASSERT (FALSE);
    return Status;
  }

  GTBlockInfo.GTBlockTimerFrameCount = FrameCount;
  GTBlockInfo.GTBlockTimerFrameToken = FrameToken;

  Status = AddSingleCmObj (
             FdtParserHandle,
             CREATE_CM_ARM_OBJECT_ID (EArmObjPlatformGTBlockInfo),
             &GTBlockInfo,
             sizeof (CM_ARM_GTBLOCK_INFO),
             NULL
             );
  if (EFI_ERROR (Status)) {
    ASSERT (FALSE);
  }

  return Status;
}

/**
  Parse platform generic timer block and frame information from the DT.

  This parser populates:
   - EArmObjPlatformGTBlockInfo
   - EArmObjGTBlockTimerFrameInfo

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
ArmGTBlockParser (
  IN  CONST FDT_HW_INFO_PARSER_HANDLE  FdtParserHandle,
  IN        INT32                      FdtBranch
  )
{
  EFI_STATUS  Status;
  UINT32      NodeCount;
  UINT32      Index;
  INT32       GTBlockNode;
  VOID        *Fdt;

  if (FdtParserHandle == NULL) {
    ASSERT (FALSE);
    return EFI_INVALID_PARAMETER;
  }

  Fdt    = FdtParserHandle->Fdt;
  Status = FdtCountCompatNodeInBranch (
             Fdt,
             FdtBranch,
             &GTBlockCompatibleInfo,
             &NodeCount
             );
  if (EFI_ERROR (Status)) {
    ASSERT (FALSE);
    return Status;
  }

  if (NodeCount == 0) {
    return EFI_NOT_FOUND;
  }

  GTBlockNode = FdtBranch;
  for (Index = 0; Index < NodeCount; Index++) {
    Status = FdtGetNextCompatNodeInBranch (
               Fdt,
               FdtBranch,
               &GTBlockCompatibleInfo,
               &GTBlockNode
               );
    if (EFI_ERROR (Status)) {
      // Should have found the node.
      ASSERT (FALSE);
      if (Status == EFI_NOT_FOUND) {
        Status = EFI_ABORTED;
      }

      return Status;
    }

    Status = GTBlockNodeParser (FdtParserHandle, GTBlockNode);
    if (Status == EFI_NOT_FOUND) {
      ASSERT (FALSE);
      return EFI_ABORTED;
    }

    if (EFI_ERROR (Status)) {
      ASSERT (FALSE);
      return Status;
    }
  }

  return EFI_SUCCESS;
}
