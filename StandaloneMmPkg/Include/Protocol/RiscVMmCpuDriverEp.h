/** @file
  RISC-V MM CPU driver entry point for forwarded MM requests.

  Copyright (c) 2024, Arm Limited. All rights reserved.<BR>
  Copyright (c) 2026, American Megatrends International LLC. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#pragma once

#include <PiMm.h>

/// Protocol published by the RISC-V Standalone MM CPU driver.
#define EDKII_RISCV_MM_CPU_DRIVER_EP_PROTOCOL_GUID  { \
  0x71375231, 0x33ff, 0x400e, { 0xa9, 0x23, 0x06, 0x9f, 0xbb, 0xa8, 0x02, 0x94 } \
  }

/**
  Invoke the MM Foundation through the registered CPU driver.

  @param[in] EventId         RPMI MM service ID.
  @param[in] CpuNumber       Logical CPU index, not a physical hart ID.
  @param[in] CommBufferAddr  Physical address of the PI communication buffer.

  @retval EFI_SUCCESS            The MM Foundation processed the entry.
  @retval EFI_INVALID_PARAMETER  The CPU index is invalid.
  @retval EFI_UNSUPPORTED        The Foundation has not registered its entry.
**/
typedef
EFI_STATUS
(EFIAPI *EDKII_RISCV_MM_CPU_DRIVER_ENTRYPOINT)(
  IN UINTN  EventId,
  IN UINTN  CpuNumber,
  IN UINTN  CommBufferAddr
  );

typedef struct {
  EDKII_RISCV_MM_CPU_DRIVER_ENTRYPOINT    MmCpuDriverEntryPoint;
} EDKII_RISCV_MM_CPU_DRIVER_EP_PROTOCOL;

extern EFI_GUID  gEdkiiRiscVMmCpuDriverEpProtocolGuid;
