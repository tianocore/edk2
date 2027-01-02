/** @file
  RISC-V IOMMU parser: builds the RIMT Configuration Manager objects.

  Copyright (c) Microsoft Corporation.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#pragma once

/** RISC-V IOMMU parser: RIMT objects for every enabled "riscv,iommu" and
    "riscv,pci-iommu" node and every PCIe host bridge with an "iommu-map".

  @param [in]  FdtParserHandle  A handle to the parser instance.
  @param [in]  FdtBranch        When searching for DT node name, restrict
                                the search to this Device Tree branch.

  @retval EFI_SUCCESS       The function completed successfully.
  @retval EFI_NOT_FOUND     No IOMMU in the Device Tree.
  @retval EFI_UNSUPPORTED   Too many IOMMUs or map entries.
**/
EFI_STATUS
EFIAPI
RiscVIommuParser (
  IN  CONST FDT_HW_INFO_PARSER_HANDLE  FdtParserHandle,
  IN        INT32                      FdtBranch
  );
