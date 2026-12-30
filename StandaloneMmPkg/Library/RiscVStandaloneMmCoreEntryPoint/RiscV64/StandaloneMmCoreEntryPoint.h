/** @file
  Platform handoff to the RISC-V Standalone MM Foundation.

Copyright (c) 2025, Rivos Inc. All rights reserved.<BR>
Copyright (c) 2026, American Megatrends International LLC. All rights reserved.<BR>

SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#pragma once

#define BOOT_INFO_STACK_BASE_OFFSET  24

#ifndef __ASSEMBLER__

  #include <Uefi.h>
  #include <Guid/MmCommBuffer.h>

#define CPU_INFO_FLAG_PRIMARY_CPU  BIT0

typedef struct {
  UINT32    ProcessorId;
  UINT32    Package;
  UINT32    Core;
  UINT32    Flags;
} RISCV_MM_CPU_INFO;

typedef struct {
  UINT64               MmMemBase;
  UINT64               MmMemLimit;
  UINT64               MmImageBase;
  UINT64               MmStackBase;       ///< Exclusive top of the downward-growing stack.
  UINT64               MmHeapBase;        ///< EFI page-aligned start of the MM heap.
  UINT64               MmNsCommBufBase;
  UINT64               MmImageSize;
  UINT64               MmPcpuStackSize;
  UINT64               MmHeapSize;        ///< Whole EFI pages, expressed in bytes.
  UINT64               MmNsCommBufSize;
  UINT32               NumMmMemRegions;
  UINT32               NumCpus;
  UINT32               MpxyChannelId;     ///< Request Forward channel in the MM domain.
  RISCV_MM_CPU_INFO    CpuInfo;
} RISCV_MM_BOOT_INFO;

STATIC_ASSERT (
  BOOT_INFO_STACK_BASE_OFFSET == OFFSET_OF (RISCV_MM_BOOT_INFO, MmStackBase),
  "Boot information stack offset must match the assembly entry point"
  );

/**
  Build the initial HOB list for the MM Core.

  The heap must hold the page-rounded HOB list, the initial memory map and
  pool, and the MM-private copy of the communication buffer. The platform
  must also budget for firmware volumes, drivers and other allocations.

  @param[in]  PayloadBootInfo      Boot information supplied by the platform.
  @param[out] CommunicationStatus  MM-private status storage for the lifetime of the core.

  @return The HOB list, or NULL if validation or allocation fails.
**/
VOID *
EFIAPI
CreateHobListFromBootInfo (
  IN  CONST RISCV_MM_BOOT_INFO  *PayloadBootInfo,
  OUT MM_COMM_BUFFER_STATUS     *CommunicationStatus
  );

/**
  The entry point of Standalone MM Foundation.

  @param[in] CpuId               Physical boot hart ID.
  @param[in] PayloadInfoAddress  Boot information supplied by the platform.
**/
VOID
EFIAPI
CModuleEntryPoint (
  IN UINT64  CpuId,
  IN VOID    *PayloadInfoAddress
  );

#endif /* __ASSEMBLER__ */
