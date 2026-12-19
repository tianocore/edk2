/** @file
  RISC-V platform information protocol.

  Copyright (c) 2026, American Megatrends International LLC.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#pragma once

#include <Uefi.h>

#define RISCV_PLATFORM_INFO_PROTOCOL_GUID \
  { \
    0xc5a6e0fb, 0xcccb, 0x47ad, { 0xbd, 0x88, 0x5d, 0x33, 0x3d, 0x2b, 0x9b, 0xce } \
  }

#define RISCV_PLATFORM_INFO_PROTOCOL_REVISION  0x00010000

typedef struct {
  UINT64    Revision;
  UINTN     BootHartId;
} RISCV_PLATFORM_INFO_PROTOCOL;

extern EFI_GUID  gRiscVPlatformInfoProtocolGuid;
