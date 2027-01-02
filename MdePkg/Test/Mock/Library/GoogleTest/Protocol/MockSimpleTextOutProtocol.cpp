/** @file
  Google Test mock for EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL

  Copyright (C) 2026 Advanced Micro Devices, Inc. All rights reserved.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <GoogleTest/Protocol/MockSimpleTextOutProtocol.h>

MOCK_INTERFACE_DEFINITION (MockSimpleTextOutProtocol);
MOCK_FUNCTION_DEFINITION (MockSimpleTextOutProtocol, TextQueryMode, 4, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockSimpleTextOutProtocol, TextSetMode, 2, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockSimpleTextOutProtocol, TextOutputString, 2, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockSimpleTextOutProtocol, TextReset, 2, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockSimpleTextOutProtocol, TextTestString, 2, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockSimpleTextOutProtocol, TextSetAttribute, 2, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockSimpleTextOutProtocol, TextClearScreen, 1, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockSimpleTextOutProtocol, TextSetCursorPosition, 3, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockSimpleTextOutProtocol, TextEnableCursor, 2, EFIAPI);

EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL  SIMPLE_TEXT_OUTPUT_PROTOCOL_INSTANCE = {
  TextReset,             // Reset
  TextOutputString,      // OutputString
  TextTestString,        // TestString
  TextQueryMode,         // QueryMode
  TextSetMode,           // SetMode
  TextSetAttribute,      // SetAttribute
  TextClearScreen,       // ClearScreen
  TextSetCursorPosition, // SetCursorPosition
  TextEnableCursor,      // EnableCursor
  NULL                   // Mode
};

extern "C" {
  EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL  *gSimpleTextOutProtocol = &SIMPLE_TEXT_OUTPUT_PROTOCOL_INSTANCE;
}
