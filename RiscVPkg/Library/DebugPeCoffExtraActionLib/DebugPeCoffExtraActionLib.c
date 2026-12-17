/** @file
  RISC-V PE/COFF extra-action library for GDB source-level debugging.

  The GCC build first links an ELF file named <Module>.dll, copies that
  unstripped file to <Module>.debug, then strips the .dll before GenFw creates
  the PE/COFF image.  The PE/COFF CodeView record therefore names the stripped
  .dll.  Translate that suffix in the emitted GDB command so GDB loads the
  preserved ELF/DWARF companion file instead.

  Copyright (c) 2026, American Megatrends International LLC.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Base.h>

#include <Library/BaseLib.h>
#include <Library/DebugLib.h>
#include <Library/PeCoffExtraActionLib.h>

#define GCC_ELF_SUFFIX         ".dll"
#define GCC_ELF_SUFFIX_LENGTH  (sizeof (GCC_ELF_SUFFIX) - 1)

/**
  Reports a GDB add-symbol-file command for a relocated PE/COFF image.

  The linked ELF .text section and the PE/COFF .text section use the same RVA
  on this platform.  Adding SizeOfHeaders to ImageAddress consequently gives
  GDB the runtime .text address; GDB derives the relocation delta for the
  remaining allocatable sections from the ELF image.

  @param[in] ImageContext  The relocated PE/COFF image context.
**/
STATIC
VOID
ReportGdbAddSymbolFile (
  IN PE_COFF_LOADER_IMAGE_CONTEXT  *ImageContext
  )
{
  CONST CHAR8  *SymbolPath;
  UINTN        SymbolPathLength;
  UINTN        TextAddress;

  ASSERT (ImageContext != NULL);

  SymbolPath = (CONST CHAR8 *)ImageContext->PdbPointer;
  if (SymbolPath == NULL) {
    DEBUG ((
      DEBUG_LOAD | DEBUG_INFO,
      "Loading driver at 0x%p EntryPoint=0x%p\n",
      (VOID *)(UINTN)ImageContext->ImageAddress,
      (VOID *)(UINTN)ImageContext->EntryPoint
      ));
    return;
  }

  TextAddress      = (UINTN)ImageContext->ImageAddress + ImageContext->SizeOfHeaders;
  SymbolPathLength = AsciiStrLen (SymbolPath);

  if ((SymbolPathLength > GCC_ELF_SUFFIX_LENGTH) &&
      (AsciiStrnCmp (
         SymbolPath + SymbolPathLength - GCC_ELF_SUFFIX_LENGTH,
         GCC_ELF_SUFFIX,
         GCC_ELF_SUFFIX_LENGTH
         ) == 0))
  {
    DEBUG ((
      DEBUG_LOAD | DEBUG_INFO,
      "add-symbol-file %.*a.debug 0x%p\n",
      SymbolPathLength - GCC_ELF_SUFFIX_LENGTH,
      SymbolPath,
      (VOID *)TextAddress
      ));
  } else {
    DEBUG ((
      DEBUG_LOAD | DEBUG_INFO,
      "add-symbol-file %a 0x%p\n",
      SymbolPath,
      (VOID *)TextAddress
      ));
  }
}

/**
  Performs additional actions after a PE/COFF image has been loaded and
  relocated.

  @param[in,out] ImageContext  The loaded PE/COFF image context.
**/
VOID
EFIAPI
PeCoffLoaderRelocateImageExtraAction (
  IN OUT PE_COFF_LOADER_IMAGE_CONTEXT  *ImageContext
  )
{
  ASSERT (ImageContext != NULL);

 #ifdef __GNUC__
  ReportGdbAddSymbolFile (ImageContext);
 #else
  DEBUG ((
    DEBUG_LOAD | DEBUG_INFO,
    "Loading driver at 0x%p EntryPoint=0x%p\n",
    (VOID *)(UINTN)ImageContext->ImageAddress,
    (VOID *)(UINTN)ImageContext->EntryPoint
    ));
 #endif
}

/**
  Performs additional actions immediately before a PE/COFF image is unloaded.

  @param[in,out] ImageContext  The loaded PE/COFF image context.
**/
VOID
EFIAPI
PeCoffLoaderUnloadImageExtraAction (
  IN OUT PE_COFF_LOADER_IMAGE_CONTEXT  *ImageContext
  )
{
  UINTN  TextAddress;

  ASSERT (ImageContext != NULL);

 #ifdef __GNUC__
  TextAddress = (UINTN)ImageContext->ImageAddress + ImageContext->SizeOfHeaders;
  DEBUG ((DEBUG_LOAD | DEBUG_INFO, "remove-symbol-file -a 0x%p\n", (VOID *)TextAddress));
 #else
  DEBUG ((DEBUG_LOAD | DEBUG_INFO, "Unloading driver at 0x%p\n", (VOID *)(UINTN)ImageContext->ImageAddress));
 #endif
}
