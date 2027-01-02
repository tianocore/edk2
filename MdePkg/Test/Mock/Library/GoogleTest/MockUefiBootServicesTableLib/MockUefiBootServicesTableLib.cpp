/** @file
  Google Test mocks for UefiBootServicesTableLib

  Copyright (c) Microsoft Corporation.
  Copyright (C) 2026 Advanced Micro Devices, Inc. All rights reserved.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/
#include <GoogleTest/Library/MockUefiBootServicesTableLib.h>

MOCK_INTERFACE_DEFINITION (MockUefiBootServicesTableLib);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_GetMemoryMap, 5, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_CreateEvent, 5, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_CloseEvent, 1, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_HandleProtocol, 3, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_SetMem, 3, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_LocateHandleBuffer, 5, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_LocateProtocol, 3, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_RegisterProtocolNotify, 3, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_SignalEvent, 1, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_InstallProtocolInterface, 4, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_CreateEventEx, 6, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_LocateDevicePath, 3, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_OpenProtocol, 6, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_CloseProtocol, 4, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_InstallConfigurationTable, 2, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_AllocatePages, 4, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_FreePages, 2, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_AllocatePool, 3, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_FreePool, 1, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_ConnectController, 4, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_DisconnectController, 3, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_RaiseTPL, 1, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_RestoreTPL, 1, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_SetTimer, 3, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_WaitForEvent, 3, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_CheckEvent, 1, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_ReinstallProtocolInterface, 4, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_UninstallProtocolInterface, 3, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_LocateHandle, 5, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_LoadImage, 6, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_StartImage, 3, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_Exit, 4, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_UnloadImage, 1, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_ExitBootServices, 2, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_GetNextMonotonicCount, 1, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_Stall, 1, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_SetWatchdogTimer, 4, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_OpenProtocolInformation, 4, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_ProtocolsPerHandle, 3, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_CalculateCrc32, 3, EFIAPI);
MOCK_FUNCTION_DEFINITION (MockUefiBootServicesTableLib, gBS_CopyMem, 3, EFIAPI);

static EFI_BOOT_SERVICES  LocalBs = {
  { 0, 0, 0, 0, 0 },              // EFI_TABLE_HEADER
  gBS_RaiseTPL,                   // EFI_RAISE_TPL
  gBS_RestoreTPL,                 // EFI_RESTORE_TPL
  gBS_AllocatePages,              // EFI_ALLOCATE_PAGES
  gBS_FreePages,                  // EFI_FREE_PAGES
  gBS_GetMemoryMap,               // EFI_GET_MEMORY_MAP
  gBS_AllocatePool,               // EFI_ALLOCATE_POOL
  gBS_FreePool,                   // EFI_FREE_POOL
  gBS_CreateEvent,                // EFI_CREATE_EVENT
  gBS_SetTimer,                   // EFI_SET_TIMER
  gBS_WaitForEvent,               // EFI_WAIT_FOR_EVENT
  gBS_SignalEvent,                // EFI_SIGNAL_EVENT
  gBS_CloseEvent,                 // EFI_CLOSE_EVENT
  gBS_CheckEvent,                 // EFI_CHECK_EVENT
  gBS_InstallProtocolInterface,   // EFI_INSTALL_PROTOCOL_INTERFACE
  gBS_ReinstallProtocolInterface, // EFI_REINSTALL_PROTOCOL_INTERFACE
  gBS_UninstallProtocolInterface, // EFI_UNINSTALL_PROTOCOL_INTERFACE
  gBS_HandleProtocol,             // EFI_HANDLE_PROTOCOL
  NULL,                           // VOID
  gBS_RegisterProtocolNotify,     // EFI_REGISTER_PROTOCOL_NOTIFY
  gBS_LocateHandle,               // EFI_LOCATE_HANDLE
  gBS_LocateDevicePath,           // EFI_LOCATE_DEVICE_PATH
  gBS_InstallConfigurationTable,  // EFI_INSTALL_CONFIGURATION_TABLE
  gBS_LoadImage,                  // EFI_IMAGE_LOAD
  gBS_StartImage,                 // EFI_IMAGE_START
  gBS_Exit,                       // EFI_EXIT
  gBS_UnloadImage,                // EFI_IMAGE_UNLOAD
  gBS_ExitBootServices,           // EFI_EXIT_BOOT_SERVICES
  gBS_GetNextMonotonicCount,      // EFI_GET_NEXT_MONOTONIC_COUNT
  gBS_Stall,                      // EFI_STALL
  gBS_SetWatchdogTimer,           // EFI_SET_WATCHDOG_TIMER
  gBS_ConnectController,          // EFI_CONNECT_CONTROLLER
  gBS_DisconnectController,       // EFI_DISCONNECT_CONTROLLER
  gBS_OpenProtocol,               // EFI_OPEN_PROTOCOL
  gBS_CloseProtocol,              // EFI_CLOSE_PROTOCOL
  gBS_OpenProtocolInformation,    // EFI_OPEN_PROTOCOL_INFORMATION
  gBS_ProtocolsPerHandle,         // EFI_PROTOCOLS_PER_HANDLE
  gBS_LocateHandleBuffer,         // EFI_LOCATE_HANDLE_BUFFER
  gBS_LocateProtocol,             // EFI_LOCATE_PROTOCOL
  NULL,                           // EFI_INSTALL_MULTIPLE_PROTOCOL_INTERFACES
  NULL,                           // EFI_UNINSTALL_MULTIPLE_PROTOCOL_INTERFACES
  gBS_CalculateCrc32,             // EFI_CALCULATE_CRC32
  gBS_CopyMem,                    // EFI_COPY_MEM
  gBS_SetMem,                     // EFI_SET_MEM
  gBS_CreateEventEx               // EFI_CREATE_EVENT_EX
};

extern "C" {
  EFI_BOOT_SERVICES  *gBS         = &LocalBs;
  EFI_HANDLE         gImageHandle = NULL;
  EFI_SYSTEM_TABLE   *gST         = NULL;
}
