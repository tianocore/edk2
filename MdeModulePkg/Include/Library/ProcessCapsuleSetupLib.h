/** @file
  Library that implements update-capsule setup callback

  Copyright (c) 2026, Arm Ltd. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#pragma once

#include <Base.h>
#include <Uefi.h>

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
PrepareProcessTheseCapsuleImages (
  IN EFI_CAPSULE_HEADER  **CapsuleHeaderArray,
  IN UINTN               CapsuleCount
  );

/**
  After processing capsule image, do additional cleanup.

  @param[in]  Abort              Updating is failed or not.
  @param[in]  CapsuleHeader      If Abort is true, the failed capsule header.
                                 Otherwise, NULL.

**/
VOID
EFIAPI
CleanupProcessTheseCapsuleImages (
  IN BOOLEAN             Abort,
  IN EFI_CAPSULE_HEADER  *CapsuleHeader
  );
