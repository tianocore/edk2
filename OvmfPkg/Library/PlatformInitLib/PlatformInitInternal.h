/** @file
  Internal declarations for PlatformInitLib.

  Copyright (c) 2026, Google LLC. All rights reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#pragma once

#include <Library/PlatformInitLib.h>

typedef
EFI_STATUS
(EFIAPI *PLATFORM_SCAN_E820_FUNC)(
  IN     E820_SCAN_CALLBACK     Callback,
  IN OUT EFI_HOB_PLATFORM_INFO  *PlatformInfoHob
  );

typedef
VOID
(EFIAPI *PLATFORM_INIT_FUNC)(
  IN OUT EFI_HOB_PLATFORM_INFO  *PlatformInfoHob
  );

typedef
UINTN
(EFIAPI *PLATFORM_GET_CPU_HP_BASE_FUNC)(
  IN EFI_HOB_PLATFORM_INFO  *PlatformInfoHob
  );

typedef struct {
  CONST CHAR8                      *Name;
  BOOLEAN                          UseMtrr;
  BOOLEAN                          HasPciExpress;
  PLATFORM_SCAN_E820_FUNC          ScanE820;
  PLATFORM_INIT_FUNC               AddressWidthInit;
  PLATFORM_INIT_FUNC               Uc32BaseInit;
  PLATFORM_INIT_FUNC               MemMapInit;
  PLATFORM_INIT_FUNC               MiscInit;
  PLATFORM_GET_CPU_HP_BASE_FUNC    GetCpuHpBase;
} PLATFORM_INIT_OPS;

CONST PLATFORM_INIT_OPS *
EFIAPI
PlatformGetInitOps (
  IN EFI_HOB_PLATFORM_INFO  *PlatformInfoHob
  );

extern CONST PLATFORM_INIT_OPS  mQemuI440fxOps;
extern CONST PLATFORM_INIT_OPS  mQemuQ35Ops;
extern CONST PLATFORM_INIT_OPS  mCloudHvOps;
extern CONST PLATFORM_INIT_OPS  mMicrovmOps;
extern CONST PLATFORM_INIT_OPS  mAliothOps;

EFI_STATUS
PlatformScanE820 (
  IN     E820_SCAN_CALLBACK     Callback,
  IN OUT EFI_HOB_PLATFORM_INFO  *PlatformInfoHob
  );

VOID
PlatformGetFirstNonAddressCB (
  IN     EFI_E820_ENTRY64       *E820Entry,
  IN OUT EFI_HOB_PLATFORM_INFO  *PlatformInfoHob
  );

UINT64
PlatformGetSystemMemorySizeAbove4gb (
  VOID
  );

VOID
EFIAPI
PlatformAddressWidthFromCpuid (
  IN OUT EFI_HOB_PLATFORM_INFO  *PlatformInfoHob,
  IN     BOOLEAN                QemuQuirk
  );
