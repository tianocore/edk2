/** @file
  RISC-V platform ISA feature discovery.

  Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#pragma once

#include <Base.h>

#define RISCV_FEATURE_ZICBOM  BIT0
#define RISCV_FEATURE_SSTC    BIT1
#define RISCV_FEATURE_SVPBMT  BIT2
#define RISCV_FEATURE_ZKR     BIT3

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
  );
