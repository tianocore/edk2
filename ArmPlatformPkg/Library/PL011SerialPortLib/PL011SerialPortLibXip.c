/** @file
  Stateless initialization-state backend for XIP-safe PL011SerialPortLib.

  This backend maintains no mutable global state so that PL011SerialPortLib
  can execute directly from flash (XIP) as well as from RAM.

  Copyright (c) 2026, NVIDIA CORPORATION & AFFILIATES. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include "PL011SerialPortLibInternal.h"

/**
  Return whether the PL011 serial port library has been initialized.

  The stateless XIP backend keeps no mutable state and always reports the
  serial port as ready.

  @retval TRUE   Always returned by the stateless XIP backend.

**/
BOOLEAN
PL011SerialPortIsInitialized (
  VOID
  )
{
  return TRUE;
}

/**
  Record that the PL011 serial port library has been initialized.

  This is a no-op for the stateless XIP backend to avoid writing to
  read-only or flash-mapped memory.

**/
VOID
PL011SerialPortSetInitialized (
  VOID
  )
{
}
