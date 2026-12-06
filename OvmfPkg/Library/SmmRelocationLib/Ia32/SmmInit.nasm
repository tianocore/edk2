;------------------------------------------------------------------------------ ;
; Copyright (c) 2024, Intel Corporation. All rights reserved.<BR>
; SPDX-License-Identifier: BSD-2-Clause-Patent
;
; Module Name:
;
;   SmmInit.nasm
;
; Abstract:
;
;   Functions for relocating SMBASE's for all processors
;
;-------------------------------------------------------------------------------

%include "StuffRsbNasm.inc"

extern ASM_PFX(SmmInitHandler)

global ASM_PFX(gPatchSmmInitCr3)
global ASM_PFX(gPatchSmmInitCr4)
global ASM_PFX(gPatchSmmInitCr0)
global ASM_PFX(gcSmmInitGdtr)
global ASM_PFX(gcSmmInitStack)
global ASM_PFX(gcSmmInitContext)
global ASM_PFX(gcSmmInitRebasedFlag)
global ASM_PFX(gcSmmInitOriginalAddress)
global ASM_PFX(gcSmmInitSize)
global ASM_PFX(gcSmmInitTemplate)

%define PROTECT_MODE_CS 0x8
%define PROTECT_MODE_DS 0x20

;
; The template runs from its copy at SMM_DEFAULT_SMBASE + SMM_HANDLER_OFFSET.
; SMM_INIT_COPY returns the address of a label of the template in that copy.
; The image itself is never written.
;
%define SMM_INIT_TEMPLATE_COPY (0x30000 + 0x8000)
%define SMM_INIT_COPY(Label) (SMM_INIT_TEMPLATE_COPY + (Label) - ASM_PFX(gcSmmInitTemplate))

    SECTION .data

NullSeg: DQ 0                   ; reserved by architecture
CodeSeg32:
            DW      -1                  ; LimitLow
            DW      0                   ; BaseLow
            DB      0                   ; BaseMid
            DB      0x9b
            DB      0xcf                ; LimitHigh
            DB      0                   ; BaseHigh
ProtModeCodeSeg32:
            DW      -1                  ; LimitLow
            DW      0                   ; BaseLow
            DB      0                   ; BaseMid
            DB      0x9b
            DB      0xcf                ; LimitHigh
            DB      0                   ; BaseHigh
ProtModeSsSeg32:
            DW      -1                  ; LimitLow
            DW      0                   ; BaseLow
            DB      0                   ; BaseMid
            DB      0x93
            DB      0xcf                ; LimitHigh
            DB      0                   ; BaseHigh
DataSeg32:
            DW      -1                  ; LimitLow
            DW      0                   ; BaseLow
            DB      0                   ; BaseMid
            DB      0x93
            DB      0xcf                ; LimitHigh
            DB      0                   ; BaseHigh
CodeSeg16:
            DW      -1
            DW      0
            DB      0
            DB      0x9b
            DB      0x8f
            DB      0
DataSeg16:
            DW      -1
            DW      0
            DB      0
            DB      0x93
            DB      0x8f
            DB      0
CodeSeg64:
            DW      -1                  ; LimitLow
            DW      0                   ; BaseLow
            DB      0                   ; BaseMid
            DB      0x9b
            DB      0xaf                ; LimitHigh
            DB      0                   ; BaseHigh
GDT_SIZE equ $ - NullSeg


    SECTION .text

global ASM_PFX(SmmStartup)

BITS 16
;
; Run the entire 16-bit transition at SMBASE + 0x8000. Jumping to the
; image with a high EIP in 16-bit mode is unsafe across QEMU page boundaries.
;
ASM_PFX(gcSmmInitTemplate):
ASM_PFX(SmmStartup):
    mov     eax, 0x80000001             ; read capability
    cpuid
    mov     ebx, edx                    ; rdmsr will change edx. keep it in ebx.
    and     ebx, BIT20                  ; extract NX capability bit
    shr     ebx, 9                      ; shift bit to IA32_EFER.NXE[BIT11] position
    mov     eax, strict dword 0         ; source operand will be patched
ASM_PFX(gPatchSmmInitCr3):
    mov     cr3, eax
o32 lgdt    [cs:ASM_PFX(gcSmmInitGdtr) - ASM_PFX(gcSmmInitTemplate) + 0x8000]
    mov     eax, strict dword 0         ; source operand will be patched
ASM_PFX(gPatchSmmInitCr4):
    mov     cr4, eax
    mov     ecx, 0xc0000080             ; IA32_EFER MSR
    rdmsr
    or      eax, ebx                    ; set NXE bit if NX is available
    wrmsr
    mov     eax, strict dword 0         ; source operand will be patched
ASM_PFX(gPatchSmmInitCr0):
    mov     di, PROTECT_MODE_DS
    mov     cr0, eax
    jmp     PROTECT_MODE_CS : dword @32bit

ASM_PFX(gcSmmInitGdtr):
    DW      GDT_SIZE - 1
    DQ      NullSeg                     ; GDT base relocated with the image before copying

;
; Data of the template, set in its copy
;
ASM_PFX(gcSmmInitStack):           DQ 0 ; top of the SMI stack
ASM_PFX(gcSmmInitContext):         DQ 0 ; argument of SmmInitHandler
ASM_PFX(gcSmmInitRebasedFlag):     DQ 0 ; flag set after RSM
ASM_PFX(gcSmmInitOriginalAddress): DQ 0 ; instruction pointer to resume after RSM

ASM_PFX(gcSmmInitSize): DW $ - ASM_PFX(gcSmmInitTemplate)

BITS 32
@32bit:
    mov     ds, edi
    mov     es, edi
    mov     fs, edi
    mov     gs, edi
    mov     ss, edi
    mov     esp, [SMM_INIT_COPY(ASM_PFX(gcSmmInitStack))]
    push    dword [SMM_INIT_COPY(ASM_PFX(gcSmmInitContext))]
    call    ASM_PFX(SmmInitHandler)
    StuffRsb32
    rsm

;
; The BSP reuses the data of the template's copy for the next processor once
; the flag is set, so the return address is taken from the copy before that.
;
BITS 32
global ASM_PFX(SmmRelocationSemaphoreComplete)
ASM_PFX(SmmRelocationSemaphoreComplete):
    push    dword [SMM_INIT_COPY(ASM_PFX(gcSmmInitOriginalAddress))]
    push    eax
    mov     eax, [SMM_INIT_COPY(ASM_PFX(gcSmmInitRebasedFlag))]
    mov     byte [eax], 1
    pop     eax
    ret

;
; VOID
; EFIAPI
; SmmInitFixupAddress (
;   IN UINT8  *TemplateCopy
;   );
;
global ASM_PFX(SmmInitFixupAddress)
ASM_PFX(SmmInitFixupAddress):
    ret
