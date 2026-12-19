/** @file
  This file declares a mock of EFI_PCI_IO_PROTOCOL.

  Every service of the protocol is mocked. RomSize and RomImage are plain
  data members -- callers set them directly on gPciIoProtocol.

  Copyright (C) 2026 Advanced Micro Devices, Inc. All rights reserved.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#pragma once

#include <Library/GoogleTestLib.h>
#include <Library/FunctionMockLib.h>

extern "C" {
  #include <Uefi.h>
  #include <Protocol/PciIo.h>
}

struct MockPciIoProtocol {
  MOCK_INTERFACE_DECLARATION (MockPciIoProtocol);

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    PciIoPollMem,
    (IN  EFI_PCI_IO_PROTOCOL        *This,
     IN  EFI_PCI_IO_PROTOCOL_WIDTH  Width,
     IN  UINT8                      BarIndex,
     IN  UINT64                     Offset,
     IN  UINT64                     Mask,
     IN  UINT64                     Value,
     IN  UINT64                     Delay,
     OUT UINT64                     *Result)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    PciIoPollIo,
    (IN  EFI_PCI_IO_PROTOCOL        *This,
     IN  EFI_PCI_IO_PROTOCOL_WIDTH  Width,
     IN  UINT8                      BarIndex,
     IN  UINT64                     Offset,
     IN  UINT64                     Mask,
     IN  UINT64                     Value,
     IN  UINT64                     Delay,
     OUT UINT64                     *Result)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    PciIoMemRead,
    (IN     EFI_PCI_IO_PROTOCOL        *This,
     IN     EFI_PCI_IO_PROTOCOL_WIDTH  Width,
     IN     UINT8                      BarIndex,
     IN     UINT64                     Offset,
     IN     UINTN                      Count,
     IN OUT VOID                       *Buffer)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    PciIoMemWrite,
    (IN     EFI_PCI_IO_PROTOCOL        *This,
     IN     EFI_PCI_IO_PROTOCOL_WIDTH  Width,
     IN     UINT8                      BarIndex,
     IN     UINT64                     Offset,
     IN     UINTN                      Count,
     IN OUT VOID                       *Buffer)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    PciIoIoRead,
    (IN     EFI_PCI_IO_PROTOCOL        *This,
     IN     EFI_PCI_IO_PROTOCOL_WIDTH  Width,
     IN     UINT8                      BarIndex,
     IN     UINT64                     Offset,
     IN     UINTN                      Count,
     IN OUT VOID                       *Buffer)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    PciIoIoWrite,
    (IN     EFI_PCI_IO_PROTOCOL        *This,
     IN     EFI_PCI_IO_PROTOCOL_WIDTH  Width,
     IN     UINT8                      BarIndex,
     IN     UINT64                     Offset,
     IN     UINTN                      Count,
     IN OUT VOID                       *Buffer)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    PciRead,
    (IN     EFI_PCI_IO_PROTOCOL        *This,
     IN     EFI_PCI_IO_PROTOCOL_WIDTH  Width,
     IN     UINT32                     Offset,
     IN     UINTN                      Count,
     IN OUT VOID                       *Buffer)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    PciWrite,
    (IN     EFI_PCI_IO_PROTOCOL        *This,
     IN     EFI_PCI_IO_PROTOCOL_WIDTH  Width,
     IN     UINT32                     Offset,
     IN     UINTN                      Count,
     IN OUT VOID                       *Buffer)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    PciIoCopyMem,
    (IN EFI_PCI_IO_PROTOCOL        *This,
     IN EFI_PCI_IO_PROTOCOL_WIDTH  Width,
     IN UINT8                      DestBarIndex,
     IN UINT64                     DestOffset,
     IN UINT8                      SrcBarIndex,
     IN UINT64                     SrcOffset,
     IN UINTN                      Count)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    PciIoMap,
    (IN     EFI_PCI_IO_PROTOCOL            *This,
     IN     EFI_PCI_IO_PROTOCOL_OPERATION  Operation,
     IN     VOID                           *HostAddress,
     IN OUT UINTN                          *NumberOfBytes,
     OUT    EFI_PHYSICAL_ADDRESS           *DeviceAddress,
     OUT    VOID                           **Mapping)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    PciIoUnmap,
    (IN EFI_PCI_IO_PROTOCOL  *This,
     IN VOID                 *Mapping)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    PciIoAllocateBuffer,
    (IN  EFI_PCI_IO_PROTOCOL  *This,
     IN  EFI_ALLOCATE_TYPE   Type,
     IN  EFI_MEMORY_TYPE     MemoryType,
     IN  UINTN               Pages,
     OUT VOID                **HostAddress,
     IN  UINT64              Attributes)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    PciIoFreeBuffer,
    (IN EFI_PCI_IO_PROTOCOL  *This,
     IN UINTN                Pages,
     IN VOID                 *HostAddress)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    PciIoFlush,
    (IN EFI_PCI_IO_PROTOCOL  *This)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    PciIoGetLocation,
    (IN  EFI_PCI_IO_PROTOCOL  *This,
     OUT UINTN                *SegmentNumber,
     OUT UINTN                *BusNumber,
     OUT UINTN                *DeviceNumber,
     OUT UINTN                *FunctionNumber)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    PciIoAttributes,
    (IN  EFI_PCI_IO_PROTOCOL                       *This,
     IN  EFI_PCI_IO_PROTOCOL_ATTRIBUTE_OPERATION  Operation,
     IN  UINT64                                   Attributes,
     OUT UINT64                                   *Result  OPTIONAL)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    PciIoGetBarAttributes,
    (IN  EFI_PCI_IO_PROTOCOL  *This,
     IN  UINT8                BarIndex,
     OUT UINT64               *Supports   OPTIONAL,
     OUT VOID                 **Resources OPTIONAL)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    PciIoSetBarAttributes,
    (IN     EFI_PCI_IO_PROTOCOL  *This,
     IN     UINT64               Attributes,
     IN     UINT8                BarIndex,
     IN OUT UINT64               *Offset,
     IN OUT UINT64               *Length)
    );
};

extern "C" {
  extern EFI_PCI_IO_PROTOCOL  *gPciIoProtocol;
}
