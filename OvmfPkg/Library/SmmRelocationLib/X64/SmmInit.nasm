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

%define LONG_MODE_CS 0x38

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
GDT_SIZE equ $ -   NullSeg


    DEFAULT REL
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
    mov     eax, strict dword 0         ; source operand will be patched
ASM_PFX(gPatchSmmInitCr3):
    mov     cr3, eax
o32 lgdt    [cs:ASM_PFX(gcSmmInitGdtr) - ASM_PFX(gcSmmInitTemplate) + 0x8000]
    mov     eax, strict dword 0         ; source operand will be patched
ASM_PFX(gPatchSmmInitCr4):
    or      ah,  2                      ; enable XMM registers access
    mov     cr4, eax
    mov     ecx, 0xc0000080             ; IA32_EFER MSR
    rdmsr
    or      ah, BIT0                    ; set LME bit
    test    ebx, BIT20                  ; check NXE capability
    jz      .1
    or      ah, BIT3                    ; set NXE bit
.1:
    wrmsr
    mov     eax, strict dword 0         ; source operand will be patched
ASM_PFX(gPatchSmmInitCr0):
    mov     cr0, eax                    ; enable protected mode & paging
    jmp     LONG_MODE_CS : dword 0      ; offset will be patched to @LongMode
@PatchLongModeOffset:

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

BITS 64
@LongMode:                              ; long-mode starts here
    mov     rsp, [abs SMM_INIT_COPY(ASM_PFX(gcSmmInitStack))]
    and     sp, 0xfff0                  ; make sure RSP is 16-byte aligned
    ;
    ; According to X64 calling convention, XMM0~5 are volatile, we need to save
    ; them before calling C-function.
    ;
    sub     rsp, 0x60
    movdqa  [rsp], xmm0
    movdqa  [rsp + 0x10], xmm1
    movdqa  [rsp + 0x20], xmm2
    movdqa  [rsp + 0x30], xmm3
    movdqa  [rsp + 0x40], xmm4
    movdqa  [rsp + 0x50], xmm5

    mov     rcx, [abs SMM_INIT_COPY(ASM_PFX(gcSmmInitContext))]
    add     rsp, -0x20
    call    ASM_PFX(SmmInitHandler)
    add     rsp, 0x20

    ;
    ; Restore XMM0~5 after calling C-function.
    ;
    movdqa  xmm0, [rsp]
    movdqa  xmm1, [rsp + 0x10]
    movdqa  xmm2, [rsp + 0x20]
    movdqa  xmm3, [rsp + 0x30]
    movdqa  xmm4, [rsp + 0x40]
    movdqa  xmm5, [rsp + 0x50]

    StuffRsb64
    rsm

;
; The BSP reuses the data of the template's copy for the next processor once
; the flag is set, so the return address is taken from the copy before that.
;
BITS 64
global ASM_PFX(SmmRelocationSemaphoreComplete)
ASM_PFX(SmmRelocationSemaphoreComplete):
    push    qword [abs SMM_INIT_COPY(ASM_PFX(gcSmmInitOriginalAddress))]
    push    rax
    mov     rax, [abs SMM_INIT_COPY(ASM_PFX(gcSmmInitRebasedFlag))]
    mov     byte [rax], 1
    pop     rax
    ret

;
; Semaphore code running in 32-bit mode
;
BITS 32
global ASM_PFX(SmmRelocationSemaphoreComplete32)
ASM_PFX(SmmRelocationSemaphoreComplete32):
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
BITS 64
global ASM_PFX(SmmInitFixupAddress)
ASM_PFX(SmmInitFixupAddress):
    lea    rax, [@LongMode]
    mov    dword [rcx + @PatchLongModeOffset - 6 - ASM_PFX(gcSmmInitTemplate)], eax

    ret
