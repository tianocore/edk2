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

  @param[in]  CapsuleHeader      Virtual pointer to to the capsule.

  @return EFI_SUCCESS            Success
  @return Others                 Error.

**/
EFI_STATUS
EFIAPI
BeginProcessThisCapsuleImage (
  IN EFI_CAPSULE_HEADER  *CapsuleHeader
  );

/**
  After processing capsule image, do additional cleanup.

  @param[in]  Abort              Updating is failed or not.
  @param[in]  CapsuleHeader      Virtual pointer to to the capsule.

**/
VOID
EFIAPI
EndProcessThisCapsuleImage (
  IN BOOLEAN             Abort,
  IN EFI_CAPSULE_HEADER  *CapsuleHeader
  );
