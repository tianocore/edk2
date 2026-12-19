/** @file
  Default implementation of architecture specific prepare/cleanup routines
  related to before/after capsule update

  Copyright (c) 2026, Arm Ltd. All rights reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include <Library/ProcessCapsuleSetupLib.h>

#include "CapsuleService.h"

/**
  Before processing capsule image, do additional check and preparation
  for update.

  @param[in]  CapsuleHeaderArray Virtual pointer to an array of virtual pointers to the capsules
                                 being passed into update capsule
  @param[in]  CapsuleCount       Number of pointers to EFI_CAPSULE_HEADER in
                                 CaspuleHeaderArray.

  @return EFI_SUCCESS            Success
  @return Others                 Error.

**/
EFI_STATUS
EFIAPI
PrepareProcessCapsuleImages (
  IN EFI_CAPSULE_HEADER  **CapsuleHeaderArray,
  IN UINTN               CapsuleCount
  )
{
  return PrepareProcessTheseCapsuleImages (CapsuleHeaderArray, CapsuleCount);
}

/**
  After processing capsule image, do additional cleanup.

  @param[in]  Abort              Updating is failed or not.
  @param[in]  CapsuleHeader      If Abort is true, the failed capsule header.
                                 Otherwise, NULL.

**/
VOID
EFIAPI
CleanupProcessCapsuleImages (
  IN BOOLEAN             Abort,
  IN EFI_CAPSULE_HEADER  *CapsuleHeader
  )
{
  CleanupProcessTheseCapsuleImages (Abort, CapsuleHeader);
}
