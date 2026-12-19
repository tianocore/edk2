/** @file
  Private definitions for the RISC-V RPMI MM communication driver.

  Copyright (c) 2016-2021, Arm Limited. All rights reserved.<BR>
  Copyright (c) 2023, Intel Corporation. All rights reserved.<BR>
  Copyright (c) 2026, American Megatrends International LLC.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#pragma once

#include <IndustryStandard/RiscVRpmiMm.h>

#define COMM_BUFFER_ATTRS  (EFI_MEMORY_WB | EFI_MEMORY_XP | EFI_MEMORY_RUNTIME)
#define MPXY_SHMEM_SIZE    EFI_PAGE_SIZE

typedef struct {
  EFI_PHYSICAL_ADDRESS    PhysicalBase;
  EFI_VIRTUAL_ADDRESS     VirtualBase;
  UINT64                  Length;
} RISCV_MM_MEM_REGION_DESCRIPTOR;
