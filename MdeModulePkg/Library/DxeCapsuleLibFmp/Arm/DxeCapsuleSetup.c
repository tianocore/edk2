/** @file
  Default implementation of architecture specific prepare/cleanup routines
  related to before/after capsule update

  Copyright (c) 2026, Arm Ltd. All rights reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include <Library/ProcessCapsuleSetupLib.h>

#include "DxeCapsuleSetup.h"

/**
  Before processing capsule image, do additional check and preparation
  for update.

  @param[in]  CapsuleHeader      Virtual pointer to to the capsule.

  @return EFI_SUCCESS            Success.
  @return Others                 Error.

**/
EFI_STATUS
EFIAPI
BeginProcessThisCapsule (
  IN EFI_CAPSULE_HEADER  *CapsuleHeader
  )
{
  return BeginProcessThisCapsuleImage (CapsuleHeader);
}

/**
  After processing capsule image, do additional cleanup.

  @param[in]  Abort              Updating is failed or not.
  @param[in]  CapsuleHeader      Virtual pointer to to the capsule.
**/
VOID
EFIAPI
EndProcessThisCapsule (
  IN BOOLEAN             Abort,
  IN EFI_CAPSULE_HEADER  *CapsuleHeader
  )
{
  EndProcessThisCapsuleImage (Abort, CapsuleHeader);
}
