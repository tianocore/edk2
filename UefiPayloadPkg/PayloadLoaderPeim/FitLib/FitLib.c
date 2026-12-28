/** @file
  FIT Load Image Support
Copyright (c) 2023, Intel Corporation. All rights reserved.<BR>
SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include "FitLib.h"

PROPERTY_DATA  PropertyData32List[] = {
  { "data-offset", PAYLOAD_ENTRY_OFFSET_OFFSET },
  { "data-size",   PAYLOAD_ENTRY_SIZE_OFFSET   }
};

/**
  Get an optional address or offset property, which may be a u32 or a u64.
  @param[in]  Fdt            Memory address of a fdt.
  @param[in]  Node           Node offset.
  @param[in]  Name           Property name.
  @param[out] Value          Property value, or 0 if the property is absent.
  @retval TRUE     The property is present.
  @retval FALSE    The property is absent or malformed.
**/
STATIC
BOOLEAN
FitGetAddress (
  IN   VOID         *Fdt,
  IN   INT32        Node,
  IN   CONST CHAR8  *Name,
  OUT  UINT64       *Value
  )
{
  CONST FDT_PROPERTY  *PropertyPtr;
  INT32               TempLen;

  *Value      = 0;
  PropertyPtr = FdtGetProperty (Fdt, Node, Name, &TempLen);
  if ((PropertyPtr != NULL) && (TempLen == (INT32)sizeof (UINT32))) {
    *Value = Fdt32ToCpu (ReadUnaligned32 ((UINT32 *)PropertyPtr->Data));
  } else if ((PropertyPtr != NULL) && (TempLen == (INT32)sizeof (UINT64))) {
    *Value = Fdt64ToCpu (ReadUnaligned64 ((UINT64 *)PropertyPtr->Data));
  } else {
    return FALSE;
  }

  return TRUE;
}

/**
  Parse the target firmware image info in FIT.
  @param[in]  Fdt            Memory address of a fdt.
  @param[in]  Firmware       Target name of an image.
  @param[out] Context        The FIT image context pointer.
  @retval EFI_NOT_FOUND      FIT node dose not find.
  @retval EFI_SUCCESS        FIT binary is loaded successfully.
**/
EFI_STATUS
EFIAPI
FitParseFirmwarePropertyData (
  IN   VOID               *Fdt,
  IN   CHAR8              *Firmware,
  OUT  FIT_IMAGE_CONTEXT  *Context
  )
{
  CONST FDT_PROPERTY  *PropertyPtr;
  INT32               ImageNode;
  INT32               TianoNode;
  INT32               TempLen;
  UINT32              *Data32;
  UINT32              *ContextOffset32;
  INT32               Index;
  UINT64              RelocStart;

  ImageNode = FdtSubnodeOffsetNameLen (Fdt, 0, "images", (INT32)AsciiStrLen ("images"));
  if (ImageNode <= 0) {
    return EFI_NOT_FOUND;
  }

  TianoNode = FdtSubnodeOffsetNameLen (Fdt, ImageNode, Firmware, (INT32)AsciiStrLen (Firmware));
  if (TianoNode <= 0) {
    return EFI_NOT_FOUND;
  }

  for (Index = 0; Index < sizeof (PropertyData32List) / sizeof (PROPERTY_DATA); Index++) {
    PropertyPtr = FdtGetProperty (Fdt, TianoNode, PropertyData32List[Index].Name, &TempLen);
    if ((PropertyPtr == NULL) || (TempLen < (INT32)sizeof (UINT32))) {
      return EFI_NOT_FOUND;
    }

    Data32           = (UINT32 *)(PropertyPtr->Data);
    ContextOffset32  = (UINT32 *)((UINTN)Context + PropertyData32List[Index].Offset);
    *ContextOffset32 = Fdt32ToCpu (*Data32);
  }

  // data-offset is relative to the end of the FIT metadata
  Context->PayloadEntryOffset += ALIGN_VALUE (FdtTotalSize (Fdt), 4);

  // load, entry-start (an offset from the load address) and reloc-start are optional
  Context->HasLoadAddress = FitGetAddress (Fdt, TianoNode, "load", &Context->PayloadLoadAddress);
  FitGetAddress (Fdt, TianoNode, "entry-start", &Context->PayloadEntryPoint);
  FitGetAddress (Fdt, TianoNode, "reloc-start", &RelocStart);
  if (RelocStart > Context->PayloadEntrySize) {
    return EFI_NOT_FOUND;
  }

  Context->RelocateTableOffset = (UINTN)RelocStart;

  // A missing or unrecognised arch defaults to 64-bit
  Context->Machine = IMAGE_FILE_MACHINE_X64;
  PropertyPtr      = FdtGetProperty (Fdt, TianoNode, "arch", &TempLen);
  if ((PropertyPtr != NULL) && (TempLen == (INT32)sizeof ("x86")) &&
      (AsciiStrnCmp (PropertyPtr->Data, "x86", TempLen) == 0))
  {
    Context->Machine = IMAGE_FILE_MACHINE_I386;
  }

  return EFI_SUCCESS;
}

/**
  Parse the FIT image info.
  @param[in]  ImageBase      Memory address of an image.
  @param[out] Context        The FIT image context pointer.
  @retval EFI_UNSUPPORTED         Unsupported binary type.
  @retval EFI_NOT_FOUND           A required FIT node or property is missing.
  @retval EFI_LOAD_ERROR          The FIT properties are inconsistent.
  @retval EFI_SUCCESS             FIT binary is loaded successfully.
**/
EFI_STATUS
EFIAPI
ParseFitImage (
  IN   VOID               *ImageBase,
  OUT  FIT_IMAGE_CONTEXT  *Context
  )
{
  VOID                *Fdt;
  INT32               ConfigNode;
  INT32               Config1Node;
  CONST FDT_PROPERTY  *PropertyPtr;
  INT32               TempLen;
  EFI_STATUS          Status;
  UINT64              UplSize;
  CHAR8               *Firmware;
  CHAR8               *Default;
  UINTN               CodeSize;
  UINTN               RelocSize;
  UINT64              Align;

  Status = FdtCheckHeader (ImageBase);
  if (EFI_ERROR (Status)) {
    return EFI_UNSUPPORTED;
  }

  Fdt = ImageBase;

  // The total size is optional, and defaults to the end of the image data
  FitGetAddress (Fdt, 0, "size", &UplSize);

  ConfigNode = FdtSubnodeOffsetNameLen (Fdt, 0, "configurations", (INT32)AsciiStrLen ("configurations"));
  if (ConfigNode <= 0) {
    return EFI_NOT_FOUND;
  }

  Default     = "conf-1";
  PropertyPtr = FdtGetProperty (Fdt, ConfigNode, "default", &TempLen);
  if ((PropertyPtr != NULL) && (TempLen > 0)) {
    Default = (CHAR8 *)(PropertyPtr->Data);
  } else {
    TempLen = sizeof ("conf-1");
  }

  Config1Node = FdtSubnodeOffsetNameLen (Fdt, ConfigNode, Default, (INT32)AsciiStrnLenS (Default, (UINTN)TempLen));
  if (Config1Node <= 0) {
    return EFI_NOT_FOUND;
  }

  PropertyPtr = FdtGetProperty (Fdt, Config1Node, "firmware", &TempLen);
  if ((PropertyPtr == NULL) || (TempLen <= 0)) {
    return EFI_NOT_FOUND;
  }

  Firmware = (CHAR8 *)(PropertyPtr->Data);

  Status = FitParseFirmwarePropertyData (Fdt, Firmware, Context);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Context->ImageBase   = (EFI_PHYSICAL_ADDRESS)(UINTN)ImageBase;
  Context->PayloadSize = (UplSize != 0) ? UplSize : (UINT64)Context->PayloadEntryOffset + Context->PayloadEntrySize;

  // The image data must lie within the FIT, and entry-start within the image code
  if ((Context->PayloadEntryOffset > Context->PayloadSize) ||
      (Context->PayloadEntrySize > Context->PayloadSize - Context->PayloadEntryOffset))
  {
    return EFI_LOAD_ERROR;
  }

  CodeSize = (Context->RelocateTableOffset != 0) ? Context->RelocateTableOffset : Context->PayloadEntrySize;
  if (Context->PayloadEntryPoint >= CodeSize) {
    return EFI_LOAD_ERROR;
  }

  // Each relocation record is an (offset, type) pair of machine words
  if (Context->RelocateTableOffset != 0) {
    RelocSize = (Context->Machine == IMAGE_FILE_MACHINE_X64) ? 2 * sizeof (UINT64) : 2 * sizeof (UINT32);
    if (((Context->PayloadEntrySize - Context->RelocateTableOffset) % RelocSize) != 0) {
      return EFI_LOAD_ERROR;
    }

    Context->RelocateTableCount = (Context->PayloadEntrySize - Context->RelocateTableOffset) / RelocSize;
  }

  // The required image alignment is optional, and must be a power of two
  if (!FitGetAddress (Fdt, 0, "align", &Align)) {
    Align = 1;
  }

  if ((Align == 0) || (Align > MAX_UINT32) || ((Align & (Align - 1)) != 0)) {
    return EFI_LOAD_ERROR;
  }

  Context->Align = (UINT32)Align;

  return EFI_SUCCESS;
}
