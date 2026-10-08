/** @file
  Google Test mock for EFI_PCI_IO_PROTOCOL

  Copyright (C) 2026 Advanced Micro Devices, Inc. All rights reserved.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <GoogleTest/Protocol/MockPciIoProtocol.h>

MOCK_INTERFACE_DEFINITION (MockPciIoProtocol);
MOCK_FUNCTION_DEFINITION (MockPciIoProtocol, PciIoPollMem, 8, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockPciIoProtocol, PciIoPollIo, 8, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockPciIoProtocol, PciIoMemRead, 6, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockPciIoProtocol, PciIoMemWrite, 6, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockPciIoProtocol, PciIoIoRead, 6, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockPciIoProtocol, PciIoIoWrite, 6, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockPciIoProtocol, PciRead, 5, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockPciIoProtocol, PciWrite, 5, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockPciIoProtocol, PciIoCopyMem, 7, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockPciIoProtocol, PciIoMap, 6, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockPciIoProtocol, PciIoUnmap, 2, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockPciIoProtocol, PciIoAllocateBuffer, 6, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockPciIoProtocol, PciIoFreeBuffer, 3, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockPciIoProtocol, PciIoFlush, 1, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockPciIoProtocol, PciIoGetLocation, 5, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockPciIoProtocol, PciIoAttributes, 4, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockPciIoProtocol, PciIoGetBarAttributes, 4, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockPciIoProtocol, PciIoSetBarAttributes, 5, EFIAPI);

EFI_PCI_IO_PROTOCOL  PCI_IO_PROTOCOL_INSTANCE = {
  PciIoPollMem,                    // PollMem
  PciIoPollIo,                     // PollIo
  { PciIoMemRead, PciIoMemWrite }, // Mem
  { PciIoIoRead,  PciIoIoWrite  }, // Io
  { PciRead,      PciWrite      }, // Pci
  PciIoCopyMem,                    // CopyMem
  PciIoMap,                        // Map
  PciIoUnmap,                      // Unmap
  PciIoAllocateBuffer,             // AllocateBuffer
  PciIoFreeBuffer,                 // FreeBuffer
  PciIoFlush,                      // Flush
  PciIoGetLocation,                // GetLocation
  PciIoAttributes,                 // Attributes
  PciIoGetBarAttributes,           // GetBarAttributes
  PciIoSetBarAttributes,           // SetBarAttributes
  0,                               // RomSize
  NULL                             // RomImage
};

extern "C" {
  EFI_PCI_IO_PROTOCOL  *gPciIoProtocol = &PCI_IO_PROTOCOL_INSTANCE;
}
