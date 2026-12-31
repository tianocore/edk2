/** @file
  Google Test mocks for ResetSystemLib

  Copyright (c) 2026, Intel Corporation. All rights reserved.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#ifndef MOCK_RESET_SYSTEM_LIB_H_
#define MOCK_RESET_SYSTEM_LIB_H_

#include <Library/GoogleTestLib.h>
#include <Library/FunctionMockLib.h>
extern "C" {
  #include <Library/ResetSystemLib.h>
}

struct MockResetSystemLib {
  MOCK_INTERFACE_DECLARATION (MockResetSystemLib);

  MOCK_FUNCTION_DECLARATION (
    VOID,
    ResetCold,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    ResetWarm,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    ResetShutdown,
    ()
    );
};

#endif // MOCK_RESET_SYSTEM_LIB_H_
