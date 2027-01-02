/** @file
  RAM-backed initialization-state backend for PL011SerialPortLibRam.

  This backend tracks initialization in a mutable global variable so that
  SerialPortLib entry points behave like a Null library until
  SerialPortInitialize() succeeds. It requires writable memory and must not
  be used by XIP modules executing directly from flash.

  Copyright (c) 2025 - 2026, NVIDIA CORPORATION & AFFILIATES. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include "PL011SerialPortLibInternal.h"

//
// TRUE when the library has been initialized. When FALSE, this library will
// behave like a Null library.
//
STATIC BOOLEAN  mInitialized = FALSE;

/**
  Return whether the PL011 serial port library has been initialized.

  @retval TRUE   SerialPortInitialize() has completed successfully.
  @retval FALSE  SerialPortInitialize() has not succeeded yet.

**/
BOOLEAN
PL011SerialPortIsInitialized (
  VOID
  )
{
  return mInitialized;
}

/**
  Record that the PL011 serial port library has been initialized.

**/
VOID
PL011SerialPortSetInitialized (
  VOID
  )
{
  mInitialized = TRUE;
}
