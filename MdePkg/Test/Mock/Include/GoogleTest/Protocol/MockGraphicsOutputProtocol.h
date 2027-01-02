/** @file
  This file declares a mock of EFI_GRAPHICS_OUTPUT_PROTOCOL.

  Every service of the protocol is mocked. Mode is a plain data pointer
  (not a method) -- callers populate their own
  EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE instance directly and assign it to
  gGraphicsOutputProtocol->Mode, no mocking needed for it.

  Copyright (C) 2026 Advanced Micro Devices, Inc. All rights reserved.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#pragma once

#include <Library/GoogleTestLib.h>
#include <Library/FunctionMockLib.h>

extern "C" {
  #include <Uefi.h>
  #include <Protocol/GraphicsOutput.h>
}

struct MockGraphicsOutputProtocol {
  MOCK_INTERFACE_DECLARATION (MockGraphicsOutputProtocol);

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    GopQueryMode,
    (IN  EFI_GRAPHICS_OUTPUT_PROTOCOL          *This,
     IN  UINT32                                ModeNumber,
     OUT UINTN                                 *SizeOfInfo,
     OUT EFI_GRAPHICS_OUTPUT_MODE_INFORMATION  **Info)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    GopSetMode,
    (IN  EFI_GRAPHICS_OUTPUT_PROTOCOL  *This,
     IN  UINT32                       ModeNumber)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    GopBlt,
    (IN  EFI_GRAPHICS_OUTPUT_PROTOCOL       *This,
     IN  EFI_GRAPHICS_OUTPUT_BLT_PIXEL      *BltBuffer  OPTIONAL,
     IN  EFI_GRAPHICS_OUTPUT_BLT_OPERATION  BltOperation,
     IN  UINTN                              SourceX,
     IN  UINTN                              SourceY,
     IN  UINTN                              DestinationX,
     IN  UINTN                              DestinationY,
     IN  UINTN                              Width,
     IN  UINTN                              Height,
     IN  UINTN                              Delta  OPTIONAL)
    );
};

extern "C" {
  extern EFI_GRAPHICS_OUTPUT_PROTOCOL  *gGraphicsOutputProtocol;
}
