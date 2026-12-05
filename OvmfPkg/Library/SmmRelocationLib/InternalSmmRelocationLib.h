/** @file
  SMM Relocation Lib for each processor.

  This Lib produces the SMM_BASE_HOB in HOB database which tells
  the PiSmmCpuDxeSmm driver (runs at a later phase) about the new
  SMBASE for each processor. PiSmmCpuDxeSmm driver installs the
  SMI handler at the SMM_BASE_HOB.SmBase[Index]+0x8000 for processor
  Index.

  Copyright (c) 2024, Intel Corporation. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#pragma once

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/CpuExceptionHandlerLib.h>
#include <Library/DebugLib.h>
#include <Library/HobLib.h>
#include <Library/LocalApicLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PcdLib.h>
#include <Library/PeimEntryPoint.h>
#include <Library/PeiServicesLib.h>
#include <Library/SmmRelocationLib.h>
#include <Guid/SmramMemoryReserve.h>
#include <Guid/SmmBaseHob.h>
#include <Register/Intel/Cpuid.h>
#include <Register/Intel/SmramSaveStateMap.h>
#include <Protocol/MmCpu.h>

extern IA32_DESCRIPTOR  gcSmmInitGdtr;
extern CONST UINT16     gcSmmInitSize;
extern CONST UINT8      gcSmmInitTemplate[];

//
// Data fields of gcSmmInitTemplate. They are written in the copy of the
// template only, see SMM_INIT_COPY.
//
extern CONST UINT64  gcSmmInitStack;
extern CONST UINT64  gcSmmInitContext;
extern CONST UINT64  gcSmmInitRebasedFlag;
extern CONST UINT64  gcSmmInitOriginalAddress;

X86_ASSEMBLY_PATCH_LABEL  gPatchSmmInitCr0;
X86_ASSEMBLY_PATCH_LABEL  gPatchSmmInitCr3;
X86_ASSEMBLY_PATCH_LABEL  gPatchSmmInitCr4;

//
// The library writes nothing into its own image: PEI may run the image in
// place, and Tcg2Pei measures the firmware volume holding it after the
// relocation ran. SmmRelocateBases copies gcSmmInitTemplate to the default SMI
// entry point and patches the copy. SMM_INIT_COPY returns the address of a
// label of gcSmmInitTemplate in that copy.
//
#define SMM_INIT_TEMPLATE_COPY  (SMM_DEFAULT_SMBASE + SMM_HANDLER_OFFSET)
#define SMM_INIT_COPY(Label) \
  (SMM_INIT_TEMPLATE_COPY + ((UINTN)(Label) - (UINTN)gcSmmInitTemplate))

//
// Reserve enough space for the complete 16-bit SMM initialization template,
// including its embedded GDT descriptor and data fields. SmmRelocateBases
// checks this size before backing up and replacing the default SMI entry
// point.
//
#define BACK_BUF_SIZE  0x100

#define CR4_CET_ENABLE  BIT23

//
// EFER register LMA bit
//
#define LMA  BIT10

//
// State of the SMBASE relocation. It is shared by the BSP and the first SMI
// handler of the processor being relocated, and lives on the BSP's stack.
//
typedef struct {
  //
  // IDT used during SMM Init
  //
  IA32_DESCRIPTOR     SmmInitIdtr;
  //
  // SmBase for the processor being relocated
  //
  UINT64              SmBase;
  //
  // Set when the processor being relocated has left its first SMI
  //
  volatile BOOLEAN    Rebased;
} SMM_RELOCATION_CONTEXT;

/**
  This function configures the SmBase on the currently executing CPU.

  @param[in]     SmBase             The SmBase on the currently executing CPU.

**/
VOID
EFIAPI
ConfigureSmBase (
  IN UINT64  SmBase
  );

/**
  Semaphore operation for all processor relocate SMMBase.
**/
VOID
EFIAPI
SmmRelocationSemaphoreComplete (
  VOID
  );

/**
  Hook the code executed immediately after an RSM instruction on the currently
  executing CPU.  The mode of code executed immediately after RSM must be
  detected, and the appropriate hook must be selected.  Always clear the auto
  HALT restart flag if it is set.

  @param[in,out] CpuState                 Pointer to SMRAM Save State Map for the
                                          currently executing CPU.
  @param[in]     NewInstructionPointer32  Instruction pointer to use if resuming to
                                          32-bit mode from 64-bit SMM.
  @param[in]     NewInstructionPointer    Instruction pointer to use if resuming to
                                          same mode as SMM.

  @retval The value of the original instruction pointer before it was hooked.

**/
UINT64
EFIAPI
HookReturnFromSmm (
  IN OUT SMRAM_SAVE_STATE_MAP  *CpuState,
  IN     UINT64                NewInstructionPointer32,
  IN     UINT64                NewInstructionPointer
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
  );

/**
  This function fixes up the address of the function referred in the copy of
  gcSmmInitTemplate to be the absolute address.

  @param[in] TemplateCopy  The copy of gcSmmInitTemplate.
**/
VOID
EFIAPI
SmmInitFixupAddress (
  IN UINT8  *TemplateCopy
  );
