/** @file
  Google Test mocks for ResetSystemLib

  Copyright (c) 2026, Intel Corporation. All rights reserved.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <GoogleTest/Library/MockResetSystemLib.h>

MOCK_INTERFACE_DEFINITION (MockResetSystemLib);

MOCK_FUNCTION_DEFINITION (MockResetSystemLib, ResetCold,     0, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockResetSystemLib, ResetWarm,     0, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockResetSystemLib, ResetShutdown, 0, EFIAPI);
