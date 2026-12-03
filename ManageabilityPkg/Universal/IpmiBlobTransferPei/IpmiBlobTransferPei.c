/** @file

  IPMI Blob Transfer PEI driver.

  Copyright (c) 2026, Google LLC. All rights reserved.

  SPDX-License-Identifier: BSD-2-Clause-Patent

**/
#include <PiPei.h>
#include <Library/PeiServicesLib.h>
#include <Ppi/IpmiBlobTransfer.h>

#include "InternalIpmiBlobTransfer.h"

STATIC CONST EDKII_IPMI_BLOB_TRANSFER_PPI  mIpmiBlobTransferPpi = {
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

STATIC CONST EFI_PEI_PPI_DESCRIPTOR  mIpmiBlobTransferPpiList = {
  (EFI_PEI_PPI_DESCRIPTOR_PPI | EFI_PEI_PPI_DESCRIPTOR_TERMINATE_LIST),
  &gEdkiiIpmiBlobTransferPpiGuid,
  (VOID *)&mIpmiBlobTransferPpi
};

/**
  Entry point of the IPMI Blob Transfer PEIM.

  @param[in]  FileHandle   Handle of the file being invoked.
  @param[in]  PeiServices  Pointer to the PEI Services Table.

  @retval EFI_SUCCESS      The PPI was installed successfully.
  @retval Others           An error occurred while installing the PPI.

**/
EFI_STATUS
EFIAPI
IpmiBlobTransferPeiDriverEntryPoint (
  IN       EFI_PEI_FILE_HANDLE  FileHandle,
  IN CONST EFI_PEI_SERVICES     **PeiServices
  )
{
  return PeiServicesInstallPpi (&mIpmiBlobTransferPpiList);
}
