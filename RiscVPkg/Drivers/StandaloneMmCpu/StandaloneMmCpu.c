/** @file
  Installs the Standalone MM configuration and CPU entry point protocols.

  Copyright (c) 2008 - 2009, Apple Inc. All rights reserved.<BR>
  Copyright (c) 2016 HP Development Company, L.P.
  Copyright (c) 2016 - 2021, Arm Limited. All rights reserved.
  Copyright (c) 2023, Ventana Micro System Inc. All rights reserved.
  Copyright (c) 2026, American Megatrends International LLC. All rights reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include <Base.h>
#include <Pi/PiMmCis.h>
#include <Library/DebugLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/HobLib.h>

#include <Protocol/DebugSupport.h> // for EFI_SYSTEM_CONTEXT

#include <Guid/ZeroGuid.h>
#include <Guid/MmramMemoryReserve.h>

#include <StandaloneMmCpu.h>

//
// mPiMmCpuDriverEpProtocol for Cpu driver entry point to handle
// mm communication event.
//
extern EDKII_PI_MM_CPU_DRIVER_EP_PROTOCOL  mPiMmCpuDriverEpProtocol;

//
// Private copy of the MM system table for future use
//
EFI_MM_SYSTEM_TABLE  *gMmCpuSystemTable = NULL;

//
// Globals used to initialize the protocol
//
STATIC EFI_HANDLE  mMmCpuHandle = NULL;

/**
  Install the MM configuration and CPU entry point protocols.

  @param[in] ImageHandle  Handle of the driver image. Unused.
  @param[in] SystemTable  MM system table supplied by the MM core.

  @retval EFI_SUCCESS            Both protocols were installed.
  @retval EFI_INVALID_PARAMETER  SystemTable is NULL.
  @retval Others                 An MM protocol installation failed.
**/
EFI_STATUS
EFIAPI
StandaloneMmCpuInitialize (
  IN EFI_HANDLE           ImageHandle,
  IN EFI_MM_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;

  ASSERT (SystemTable != NULL);
  if (SystemTable == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  gMmCpuSystemTable = SystemTable;

  // publish the MM config protocol so the MM core can register its entry point
  Status = gMmCpuSystemTable->MmInstallProtocolInterface (
                                &mMmCpuHandle,
                                &gEfiMmConfigurationProtocolGuid,
                                EFI_NATIVE_INTERFACE,
                                &mMmConfig
                                );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  // Install  entry point of this CPU driver to allow
  // the entry point driver to be invoked upon receipt of an event in
  // DelegatedEventLoop.
  Status = gMmCpuSystemTable->MmInstallProtocolInterface (
                                &mMmCpuHandle,
                                &gEdkiiPiMmCpuDriverEpProtocolGuid,
                                EFI_NATIVE_INTERFACE,
                                &mPiMmCpuDriverEpProtocol
                                );
  if (EFI_ERROR (Status)) {
    gMmCpuSystemTable->MmUninstallProtocolInterface (
                         mMmCpuHandle,
                         &gEfiMmConfigurationProtocolGuid,
                         &mMmConfig
                         );
    return Status;
  }

  return Status;
}
