/** @file
  Semaphore mechanism to indicate to the BSP that an AP has exited SMM
  after SMBASE relocation.

  Copyright (c) 2024, Intel Corporation. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include "InternalSmmRelocationLib.h"

/**
AP Semaphore operation in 32-bit mode while BSP runs in 64-bit mode.
**/
VOID
SmmRelocationSemaphoreComplete32 (
  VOID
  );

/**
  Hook return address of SMM Save State so that semaphore code
  can be executed immediately after AP exits SMM to indicate to
  the BSP that an AP has exited SMM after SMBASE relocation.

  @param[in] RebasedFlag  A pointer to a flag that is set to TRUE
                          immediately after AP exits SMM.

**/
VOID
SemaphoreHook (
  IN volatile BOOLEAN  *RebasedFlag
  )
{
  SMRAM_SAVE_STATE_MAP  *CpuState;

  //
  // The semaphore code reads both values from the copy of gcSmmInitTemplate.
  //
  *(UINT64 *)SMM_INIT_COPY (&gcSmmInitRebasedFlag) = (UINTN)RebasedFlag;

  CpuState                                             = (SMRAM_SAVE_STATE_MAP *)(UINTN)(SMM_DEFAULT_SMBASE + SMRAM_SAVE_STATE_MAP_OFFSET);
  *(UINT64 *)SMM_INIT_COPY (&gcSmmInitOriginalAddress) = HookReturnFromSmm (
                                                           CpuState,
                                                           (UINT64)(UINTN)&SmmRelocationSemaphoreComplete32,
                                                           (UINT64)(UINTN)&SmmRelocationSemaphoreComplete
                                                           );
}
