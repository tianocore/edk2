/** @file MockDxeServicesTableLib.cpp
  Google Test mocks for DxeServicesTableLib

  Copyright (c) Microsoft Corporation.
  Copyright (C) 2026 Advanced Micro Devices, Inc. All rights reserved.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/
#include <GoogleTest/Library/MockDxeServicesTableLib.h>

MOCK_INTERFACE_DEFINITION (MockDxeServicesTableLib);
MOCK_FUNCTION_DEFINITION (MockDxeServicesTableLib, gDS_Dispatch, 0, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockDxeServicesTableLib, gDS_AddMemorySpace, 4, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockDxeServicesTableLib, gDS_AllocateMemorySpace, 7, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockDxeServicesTableLib, gDS_FreeMemorySpace, 2, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockDxeServicesTableLib, gDS_RemoveMemorySpace, 2, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockDxeServicesTableLib, gDS_AddIoSpace, 3, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockDxeServicesTableLib, gDS_AllocateIoSpace, 7, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockDxeServicesTableLib, gDS_GetIoSpaceDescriptor, 2, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockDxeServicesTableLib, gDS_FreeIoSpace, 2, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockDxeServicesTableLib, gDS_RemoveIoSpace, 2, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockDxeServicesTableLib, gDS_GetIoSpaceMap, 2, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockDxeServicesTableLib, gDS_GetMemorySpaceDescriptor, 2, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockDxeServicesTableLib, gDS_SetMemorySpaceAttributes, 3, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockDxeServicesTableLib, gDS_GetMemorySpaceMap, 2, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockDxeServicesTableLib, gDS_Schedule, 2, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockDxeServicesTableLib, gDS_Trust, 2, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockDxeServicesTableLib, gDS_ProcessFirmwareVolume, 3, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockDxeServicesTableLib, gDS_SetMemorySpaceCapabilities, 3, EFIAPI);

static EFI_DXE_SERVICES  LocalDs = {
  { 0, 0, 0, 0, 0 },                                                                   // EFI_TABLE_HEADER
  gDS_AddMemorySpace,                                                                  // EFI_ADD_MEMORY_SPACE
  gDS_AllocateMemorySpace,                                                             // EFI_ALLOCATE_MEMORY_SPACE
  gDS_FreeMemorySpace,                                                                 // EFI_FREE_MEMORY_SPACE
  gDS_RemoveMemorySpace,                                                               // EFI_REMOVE_MEMORY_SPACE
  gDS_GetMemorySpaceDescriptor,                                                        // EFI_GET_MEMORY_SPACE_DESCRIPTOR
  gDS_SetMemorySpaceAttributes,                                                        // EFI_SET_MEMORY_SPACE_ATTRIBUTES
  gDS_GetMemorySpaceMap,                                                               // EFI_GET_MEMORY_SPACE_MAP
  gDS_AddIoSpace,                                                                      // EFI_ADD_IO_SPACE
  gDS_AllocateIoSpace,                                                                 // EFI_ALLOCATE_IO_SPACE
  gDS_FreeIoSpace,                                                                     // EFI_FREE_IO_SPACE
  gDS_RemoveIoSpace,                                                                   // EFI_REMOVE_IO_SPACE
  gDS_GetIoSpaceDescriptor,                                                            // EFI_GET_IO_SPACE_DESCRIPTOR
  gDS_GetIoSpaceMap,                                                                   // EFI_GET_IO_SPACE_MAP
  gDS_Dispatch,                                                                        // EFI_DISPATCH
  gDS_Schedule,                                                                        // EFI_SCHEDULE
  gDS_Trust,                                                                           // EFI_TRUST
  gDS_ProcessFirmwareVolume,                                                           // EFI_PROCESS_FIRMWARE_VOLUME
  gDS_SetMemorySpaceCapabilities                                                       // EFI_SET_MEMORY_SPACE_CAPABILITIES
};

extern "C" {
  EFI_DXE_SERVICES  *gDS = &LocalDs;
}
