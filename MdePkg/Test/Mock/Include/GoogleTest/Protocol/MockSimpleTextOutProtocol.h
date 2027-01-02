/** @file
  This file declares a mock of EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL.

  Every service of the protocol is mocked. Mode is a plain data pointer
  (not a method) -- callers populate their own EFI_SIMPLE_TEXT_OUTPUT_MODE
  instance directly and assign it to gSimpleTextOutProtocol->Mode, no
  mocking needed for it.

  Copyright (C) 2026 Advanced Micro Devices, Inc. All rights reserved.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#pragma once

#include <Library/GoogleTestLib.h>
#include <Library/FunctionMockLib.h>

extern "C" {
  #include <Uefi.h>
  #include <Protocol/SimpleTextOut.h>
}

struct MockSimpleTextOutProtocol {
  MOCK_INTERFACE_DECLARATION (MockSimpleTextOutProtocol);

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    TextQueryMode,
    (IN  EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL  *This,
     IN  UINTN                           ModeNumber,
     OUT UINTN                           *Columns,
     OUT UINTN                           *Rows)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    TextSetMode,
    (IN  EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL  *This,
     IN  UINTN                           ModeNumber)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    TextOutputString,
    (IN  EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL  *This,
     IN  CHAR16                          *String)
    );
  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    TextReset,
    (IN EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL  *This,
     IN BOOLEAN                       ExtendedVerification)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    TextTestString,
    (IN EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL  *This,
     IN CHAR16                        *String)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    TextSetAttribute,
    (IN EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL  *This,
     IN UINTN                         Attribute)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    TextClearScreen,
    (IN EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL  *This)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    TextSetCursorPosition,
    (IN EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL  *This,
     IN UINTN                         Column,
     IN UINTN                         Row)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    TextEnableCursor,
    (IN EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL  *This,
     IN BOOLEAN                       Visible)
    );
};

extern "C" {
  extern EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL  *gSimpleTextOutProtocol;
}
