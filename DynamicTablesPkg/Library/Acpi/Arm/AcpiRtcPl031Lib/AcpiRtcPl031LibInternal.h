/** @file
  Definitions shared by the PL031 RTC SSDT builder and ASL template.

  Copyright (c) 2026, Arm Limited. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Revision Reference:
    - Arm PrimeCell Real Time Clock (PL031) Technical Reference Manual,
      ARM DDI 0224.
**/

#pragma once

/// Size of the PL031 MMIO component frame, in bytes.
#define PL031_RTC_REGION_SIZE  0x1000
