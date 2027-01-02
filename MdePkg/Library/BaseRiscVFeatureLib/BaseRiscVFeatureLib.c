/** @file
  Discover RISC-V ISA features common to all enabled CPUs in the device tree.

  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <PiPei.h>
#include <Guid/FdtHob.h>
#include <Library/BaseLib.h>
#include <Library/FdtLib.h>
#include <Library/HobLib.h>
#include <Library/PcdLib.h>
#include <Library/RiscVFeatureLib.h>

typedef struct {
  CONST CHAR8    *Name;
  UINT64         Feature;
} RISCV_ISA_FEATURE;

STATIC CONST RISCV_ISA_FEATURE  mIsaFeatures[] = {
  { "zicbom", RISCV_FEATURE_ZICBOM },
  { "sstc",   RISCV_FEATURE_SSTC   },
  { "svpbmt", RISCV_FEATURE_SVPBMT },
  { "zkr",    RISCV_FEATURE_ZKR    }
};

STATIC UINT64   mFeatures;
STATIC BOOLEAN  mFeaturesValid;

/**
  Match an extension name, allowing an optional version in legacy ISA strings.

  @param[in] Name          Extension token, not necessarily NUL-terminated.
  @param[in] Length        Length of the token.
  @param[in] AllowVersion  Whether a major/minor version suffix is allowed.

  @return The matching feature bit, or zero for an unrecognized token.
**/
STATIC
UINT64
ParseExtension (
  IN CONST CHAR8  *Name,
  IN UINTN        Length,
  IN BOOLEAN      AllowVersion
  )
{
  UINTN  FeatureIndex;
  UINTN  NameLength;
  UINTN  Position;

  for (FeatureIndex = 0; FeatureIndex < ARRAY_SIZE (mIsaFeatures); FeatureIndex++) {
    NameLength = AsciiStrLen (mIsaFeatures[FeatureIndex].Name);
    if ((Length < NameLength) ||
        (AsciiStrnCmp (Name, mIsaFeatures[FeatureIndex].Name, NameLength) != 0))
    {
      continue;
    }

    if (Length == NameLength) {
      return mIsaFeatures[FeatureIndex].Feature;
    }

    if (!AllowVersion) {
      continue;
    }

    Position = NameLength;
    while ((Position < Length) && (Name[Position] >= '0') && (Name[Position] <= '9')) {
      Position++;
    }

    if (Position == NameLength) {
      continue;
    }

    if (Position == Length) {
      return mIsaFeatures[FeatureIndex].Feature;
    }

    if ((Name[Position++] != 'p') || (Position == Length)) {
      continue;
    }

    while ((Position < Length) && (Name[Position] >= '0') && (Name[Position] <= '9')) {
      Position++;
    }

    if (Position == Length) {
      return mIsaFeatures[FeatureIndex].Feature;
    }
  }

  return 0;
}

/**
  Read the ISA features advertised by a CPU node.
  Reference: https://docs.riscv.org/reference/isa/v20240411/unpriv/naming.html

  @param[in] Fdt   The flattened device tree.
  @param[in] Node  The CPU node offset.

  @return A bitmap of advertised features, or zero for invalid ISA properties.
**/
STATIC
UINT64
GetCpuFeatures (
  IN CONST VOID  *Fdt,
  IN INT32       Node
  )
{
  CONST CHAR8  *Isa;
  INT32        Length;
  UINTN        Position;
  UINTN        Start;
  UINT64       Features;

  Features = 0;
  Isa      = (CONST CHAR8 *)FdtGetProp (Fdt, Node, "riscv,isa-extensions", &Length);
  if (Isa != NULL) {
    if ((Length <= 0) || (Isa[Length - 1] != '\0')) {
      return 0;
    }

    for (Position = 0; Position < (UINTN)Length; Position++) {
      Start = Position;
      while (Isa[Position] != '\0') {
        Position++;
      }

      if (Position == Start) {
        return 0;
      }

      Features |= ParseExtension (&Isa[Start], Position - Start, FALSE);
    }

    return Features;
  }

  if (Length != -FDT_ERR_NOTFOUND) {
    return 0;
  }

  Isa = (CONST CHAR8 *)FdtGetProp (Fdt, Node, "riscv,isa", &Length);
  if ((Isa == NULL) || (Length < 6) || (Isa[Length - 1] != '\0') ||
      (AsciiStrnCmp (Isa, "rv64", 4) != 0) || ((Isa[4] != 'i') && (Isa[4] != 'e')) ||
      (Isa[Length - 2] == '_'))
  {
    return 0;
  }

  for (Position = 4; Position < (UINTN)Length - 1; Position++) {
    if (Isa[Position] == '\0') {
      return 0;
    }
  }

  Position = 4;
  while ((Position < (UINTN)Length - 1) && (Isa[Position] != '_')) {
    Position++;
  }

  while (Position < (UINTN)Length - 1) {
    Start = ++Position;
    while ((Position < (UINTN)Length - 1) && (Isa[Position] != '_')) {
      Position++;
    }

    if (Position == Start) {
      return 0;
    }

    Features |= ParseExtension (&Isa[Start], Position - Start, TRUE);
  }

  return Features;
}

/**
  Return the ISA features common to all enabled CPUs in the platform FDT.

  The FDT is obtained from gFdtHobGuid. The riscv,isa-extensions property is
  preferred when present, otherwise the legacy riscv,isa string is parsed.
  Missing or malformed ISA information does not enable any features.
  PcdRiscVFeatureOverride can mask out detected features.

  @return A bitmap of RISCV_FEATURE_* values, or zero if the FDT is unavailable.
**/
UINT64
EFIAPI
RiscVGetFeatures (
  VOID
  )
{
  VOID         *Hob;
  CONST VOID   *Fdt;
  CONST CHAR8  *Property;
  INT32        Cpus;
  INT32        Node;
  INT32        Length;
  UINT64       Features;
  BOOLEAN      CpuFound;

  if (mFeaturesValid) {
    return mFeatures;
  }

  if (GetHobList () == NULL) {
    return 0;
  }

  Hob = GetFirstGuidHob (&gFdtHobGuid);
  if ((Hob == NULL) || (GET_GUID_HOB_DATA_SIZE (Hob) != sizeof (UINT64))) {
    return 0;
  }

  Fdt = (CONST VOID *)(UINTN)ReadUnaligned64 (GET_GUID_HOB_DATA (Hob));
  if ((Fdt == NULL) || (FdtCheckHeader (Fdt) != 0)) {
    return 0;
  }

  Cpus = FdtPathOffset (Fdt, "/cpus");
  if (Cpus < 0) {
    return 0;
  }

  Features = MAX_UINT64;
  CpuFound = FALSE;
  for (Node = FdtFirstSubnode (Fdt, Cpus); Node >= 0; Node = FdtNextSubnode (Fdt, Node)) {
    Property = (CONST CHAR8 *)FdtGetProp (Fdt, Node, "device_type", &Length);
    if ((Property == NULL) || (Length != sizeof ("cpu")) ||
        (AsciiStrnCmp (Property, "cpu", sizeof ("cpu")) != 0))
    {
      continue;
    }

    Property = (CONST CHAR8 *)FdtGetProp (Fdt, Node, "status", &Length);
    if (Property != NULL) {
      if (!(((Length == sizeof ("okay")) && (AsciiStrnCmp (Property, "okay", sizeof ("okay")) == 0)) ||
            ((Length == sizeof ("ok")) && (AsciiStrnCmp (Property, "ok", sizeof ("ok")) == 0))))
      {
        continue;
      }
    } else if (Length != -FDT_ERR_NOTFOUND) {
      return 0;
    }

    Features &= GetCpuFeatures (Fdt, Node);
    CpuFound  = TRUE;
  }

  if (!CpuFound || (Node != -FDT_ERR_NOTFOUND)) {
    return 0;
  }

  mFeatures      = Features & PcdGet64 (PcdRiscVFeatureOverride);
  mFeaturesValid = TRUE;

  return mFeatures;
}
