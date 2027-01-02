/** @file MockDxeServicesTableLib.h
  Google Test mocks for DxeServicesTableLib

  Copyright (c) Microsoft Corporation.
  Copyright (C) 2026 Advanced Micro Devices, Inc. All rights reserved.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#pragma once

#include <Library/GoogleTestLib.h>
#include <Library/FunctionMockLib.h>
extern "C" {
  #include <Uefi.h>
  #include <Pi/PiDxeCis.h>
}

//
// Declarations to handle usage of the DxeServicesTableLib by creating mock
//
struct MockDxeServicesTableLib {
  MOCK_INTERFACE_DECLARATION (MockDxeServicesTableLib);

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    gDS_Dispatch,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    gDS_AddMemorySpace,
    (IN EFI_GCD_MEMORY_TYPE   GcdMemoryType,
     IN EFI_PHYSICAL_ADDRESS  BaseAddress,
     IN UINT64                Length,
     IN UINT64                Capabilities)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    gDS_AllocateMemorySpace,
    (IN     EFI_GCD_ALLOCATE_TYPE  GcdAllocateType,
     IN     EFI_GCD_MEMORY_TYPE    GcdMemoryType,
     IN     UINTN                 Alignment,
     IN     UINT64                Length,
     IN OUT EFI_PHYSICAL_ADDRESS  *BaseAddress,
     IN     EFI_HANDLE            ImageHandle,
     IN     EFI_HANDLE            DeviceHandle)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    gDS_FreeMemorySpace,
    (IN EFI_PHYSICAL_ADDRESS  BaseAddress,
     IN UINT64                Length)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    gDS_RemoveMemorySpace,
    (IN EFI_PHYSICAL_ADDRESS  BaseAddress,
     IN UINT64                Length)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    gDS_AddIoSpace,
    (IN EFI_GCD_IO_TYPE       GcdIoType,
     IN EFI_PHYSICAL_ADDRESS  BaseAddress,
     IN UINT64                Length)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    gDS_AllocateIoSpace,
    (IN     EFI_GCD_ALLOCATE_TYPE  GcdAllocateType,
     IN     EFI_GCD_IO_TYPE        GcdIoType,
     IN     UINTN                 Alignment,
     IN     UINT64                Length,
     IN OUT EFI_PHYSICAL_ADDRESS  *BaseAddress,
     IN     EFI_HANDLE            ImageHandle,
     IN     EFI_HANDLE            DeviceHandle)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    gDS_GetIoSpaceDescriptor,
    (IN  EFI_PHYSICAL_ADDRESS         BaseAddress,
     OUT EFI_GCD_IO_SPACE_DESCRIPTOR  *Descriptor)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    gDS_FreeIoSpace,
    (IN EFI_PHYSICAL_ADDRESS  BaseAddress,
     IN UINT64                Length)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    gDS_RemoveIoSpace,
    (IN EFI_PHYSICAL_ADDRESS  BaseAddress,
     IN UINT64                Length)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    gDS_GetIoSpaceMap,
    (OUT UINTN                        *NumberOfDescriptors,
     OUT EFI_GCD_IO_SPACE_DESCRIPTOR  **IoSpaceMap)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    gDS_GetMemorySpaceDescriptor,
    (IN  EFI_PHYSICAL_ADDRESS             BaseAddress,
     OUT EFI_GCD_MEMORY_SPACE_DESCRIPTOR  *Descriptor)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    gDS_SetMemorySpaceAttributes,
    (IN EFI_PHYSICAL_ADDRESS  BaseAddress,
     IN UINT64                Length,
     IN UINT64                Attributes)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    gDS_GetMemorySpaceMap,
    (OUT UINTN                            *NumberOfDescriptors,
     OUT EFI_GCD_MEMORY_SPACE_DESCRIPTOR  **MemorySpaceMap)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    gDS_Schedule,
    (IN EFI_HANDLE      FirmwareVolumeHandle,
     IN CONST EFI_GUID  *FileName)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    gDS_Trust,
    (IN EFI_HANDLE      FirmwareVolumeHandle,
     IN CONST EFI_GUID  *FileName)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    gDS_ProcessFirmwareVolume,
    (IN  CONST VOID  *FirmwareVolumeHeader,
     IN  UINTN       Size,
     OUT EFI_HANDLE  *FirmwareVolumeHandle)
    );

  MOCK_FUNCTION_DECLARATION (
    EFI_STATUS,
    gDS_SetMemorySpaceCapabilities,
    (IN EFI_PHYSICAL_ADDRESS  BaseAddress,
     IN UINT64                Length,
     IN UINT64                Capabilities)
    );
};
