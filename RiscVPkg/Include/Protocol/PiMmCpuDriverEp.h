/** @file
  PI MM CPU driver entry point for forwarded RISC-V MM requests.
  The entry registration follows ArmPkg; its event parameters are RISC-V-specific.

  Copyright (c) 2024, Arm Limited. All rights reserved.<BR>
  Copyright (c) 2026, American Megatrends International LLC. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#pragma once

#include <PiMm.h>

#define EDKII_PI_MM_CPU_DRIVER_EP_GUID  { \
  0x71375231, 0x33ff, 0x400e, { 0xa9, 0x23, 0x06, 0x9f, 0xbb, 0xa8, 0x02, 0x94 } \
  }

/**
  Invoke the MM Foundation through the entry point published by the MM CPU driver.

  @param[in] EventId         MM service ID.
  @param[in] CpuNumber       Logical CPU index, not a physical hart ID.
  @param[in] CommBufferAddr  Physical address of the PI communication buffer.

  @retval EFI_SUCCESS            The MM Foundation processed the entry.
  @retval EFI_INVALID_PARAMETER  The CPU index is invalid.
  @retval EFI_UNSUPPORTED        The MM Foundation has not registered its entry point.
**/
typedef
EFI_STATUS
(EFIAPI *EDKII_PI_MM_CPU_DRIVER_ENTRYPOINT)(
  IN UINTN  EventId,
  IN UINTN  CpuNumber,
  IN UINTN  CommBufferAddr
  );

typedef struct _EDKII_PI_MM_CPU_DRIVER_EP_PROTOCOL EDKII_PI_MM_CPU_DRIVER_EP_PROTOCOL;

struct _EDKII_PI_MM_CPU_DRIVER_EP_PROTOCOL {
  EDKII_PI_MM_CPU_DRIVER_ENTRYPOINT    PiMmCpuDriverEntryPoint;
};

extern EFI_GUID  gEdkiiPiMmCpuDriverEpProtocolGuid;
