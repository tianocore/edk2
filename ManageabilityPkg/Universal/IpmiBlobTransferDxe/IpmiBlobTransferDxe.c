/** @file

  IPMI Blob Transfer DXE driver.

  Copyright (c) 2022-2024, NVIDIA CORPORATION & AFFILIATES. All rights reserved.
  Copyright (C) 2026 Advanced Micro Devices, Inc. All rights reserved.<BR>
  Copyright (c) 2026, Google LLC. All rights reserved.

  SPDX-License-Identifier: BSD-2-Clause-Patent

**/
#include <Library/UefiBootServicesTableLib.h>
#include <Protocol/IpmiBlobTransfer.h>

#include "InternalIpmiBlobTransfer.h"

STATIC CONST EDKII_IPMI_BLOB_TRANSFER_PROTOCOL  mIpmiBlobTransfer = {
  IpmiBlobTransferGetCount,
  IpmiBlobTransferEnumerate,
  IpmiBlobTransferOpen,
  IpmiBlobTransferRead,
  IpmiBlobTransferWrite,
  IpmiBlobTransferCommit,
  IpmiBlobTransferClose,
  IpmiBlobTransferDelete,
  IpmiBlobTransferStat,
  IpmiBlobTransferSessionStat,
  IpmiBlobTransferWriteMeta
};

/**
  This is the declaration of an EFI image entry point. This entry point is
  the same for UEFI Applications, UEFI OS Loaders, and UEFI Drivers including
  both device drivers and bus drivers.

  @param[in]  ImageHandle       The firmware allocated handle for the UEFI image.
  @param[in]  SystemTable       A pointer to the EFI System Table.

  @retval EFI_SUCCESS           The operation completed successfully.
  @retval Others                An unexpected error occurred.

**/
EFI_STATUS
EFIAPI
IpmiBlobTransferDxeDriverEntryPoint (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  return gBS->InstallMultipleProtocolInterfaces (
                &ImageHandle,
                &gEdkiiIpmiBlobTransferProtocolGuid,
                (VOID *)&mIpmiBlobTransfer,
                NULL
                );
}
