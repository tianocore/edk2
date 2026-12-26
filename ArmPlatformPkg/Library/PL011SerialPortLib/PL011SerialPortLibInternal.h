/** @file
  Internal initialization-state interface shared between the XIP-safe and
  RAM-backed PL011SerialPortLib instances.

  Copyright (c) 2026, NVIDIA CORPORATION & AFFILIATES. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#pragma once

#include <Base.h>

/**
  Return whether the PL011 serial port library has been initialized.

  @retval TRUE   The library is ready for serial port operations.
  @retval FALSE  The library has not been initialized yet.

**/
BOOLEAN
PL011SerialPortIsInitialized (
  VOID
  );

/**
  Record that the PL011 serial port library has been initialized.

**/
VOID
PL011SerialPortSetInitialized (
  VOID
  );
