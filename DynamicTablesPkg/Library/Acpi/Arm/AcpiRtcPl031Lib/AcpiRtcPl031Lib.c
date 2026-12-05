/** @file
  Generate an SSDT describing an Arm PL031 RTC.

  Copyright (c) 2026, Arm Limited. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Revision Reference:
    - ACPI Specification, Version 6.6, Section 9.17, Time and Alarm Device.
    - Arm PrimeCell Real Time Clock (PL031) Technical Reference Manual,
      ARM DDI 0224.
      https://support.arm.com/documentation/ddi0224/latest
**/

#include <Library/AcpiRtcPl031Lib.h>
#include <Library/AmlLib/AmlLib.h>
#include <Library/MemoryAllocationLib.h>

#include "AcpiRtcPl031LibInternal.h"
#include "SsdtPl031Template.h"

/**
  Build an SSDT describing an Arm PL031 RTC.

  The caller owns the returned table and must release it with FreePool().
  Installing the table is the caller's responsibility.

  The generated _CRS describes the same 4 KiB MMIO range as the
  OperationRegion using a fixed, non-cacheable, read/write memory resource.

  The table describes one RTC with a 4 KiB MMIO region. BaseAddress must be
  nonzero and aligned to the 4 KiB component size. The caller must supply
  an address appropriate for its platform, and ensure the RTC is initialized,
  running, and contains a valid time before exposing the SSDT to the OS.

  @param[in]  BaseAddress  MMIO base address of the PL031 RTC.
  @param[out] Table        Generated SSDT on success. Set to NULL on failure
                           when Table is a valid pointer.

  @retval EFI_SUCCESS            The SSDT was generated successfully.
  @retval EFI_INVALID_PARAMETER  Table is NULL, BaseAddress is zero, or
                                 BaseAddress is not 4 KiB aligned.
  @retval EFI_OUT_OF_RESOURCES   Memory allocation failed.
  @retval EFI_NOT_FOUND          An expected AML object was not found.
  @return Other errors reported during AML processing.
**/
EFI_STATUS
EFIAPI
BuildSsdtPl031Table (
  IN  UINT64                       BaseAddress,
  OUT EFI_ACPI_DESCRIPTION_HEADER  **Table
  )
{
  EFI_STATUS                   Status;
  EFI_STATUS                   CleanupStatus;
  AML_ROOT_NODE_HANDLE         RootNode;
  AML_NODE_HANDLE              BaseAddressNode;
  AML_NODE_HANDLE              DeviceNode;
  AML_OBJECT_NODE_HANDLE       CrsNode;
  EFI_ACPI_DESCRIPTION_HEADER  *NewTable;

  if (Table == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  *Table = NULL;

  // Require natural alignment to the PL031 component size.
  if ((BaseAddress == 0) ||
      !IS_ALIGNED (BaseAddress, PL031_RTC_REGION_SIZE))
  {
    return EFI_INVALID_PARAMETER;
  }

  RootNode = NULL;
  NewTable = NULL;

  Status = AmlParseDefinitionBlock (
             (CONST EFI_ACPI_DESCRIPTION_HEADER *)ssdtpl031template_aml_code,
             &RootNode
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = AmlFindNode (
             RootNode,
             "\\_SB_.RTC0.RBAS",
             &BaseAddressNode
             );
  if (EFI_ERROR (Status)) {
    goto Cleanup;
  }

  Status = AmlNameOpUpdateInteger (
             (AML_OBJECT_NODE_HANDLE)BaseAddressNode,
             BaseAddress
             );
  if (EFI_ERROR (Status)) {
    goto Cleanup;
  }

  //
  // Describe the same fixed MMIO frame used by the OperationRegion.
  //
  Status = AmlFindNode (
             RootNode,
             "\\_SB_.RTC0",
             &DeviceNode
             );
  if (EFI_ERROR (Status)) {
    goto Cleanup;
  }

  Status = AmlCodeGenNameResourceTemplate (
             "_CRS",
             DeviceNode,
             &CrsNode
             );
  if (EFI_ERROR (Status)) {
    goto Cleanup;
  }

  Status = AmlCodeGenRdQWordMemory (
             TRUE,                             // IsResourceConsumer
             TRUE,                             // PosDecode
             TRUE,                             // MinFixed
             TRUE,                             // MaxFixed
             AmlMemoryNonCacheable,
             TRUE,                             // ReadWrite
             0,                                // AddressGranularity
             BaseAddress,
             BaseAddress + (PL031_RTC_REGION_SIZE - 1),
             0,                                // AddressTranslation
             PL031_RTC_REGION_SIZE,
             0,                                // ResourceSourceIndex
             NULL,                             // ResourceSource
             AmlAddressRangeMemory,
             TRUE,                             // TypeStatic
             CrsNode,
             NULL
             );
  if (EFI_ERROR (Status)) {
    goto Cleanup;
  }

  Status = AmlSerializeDefinitionBlock (
             RootNode,
             &NewTable
             );

Cleanup:
  CleanupStatus = AmlDeleteTree (RootNode);
  if (!EFI_ERROR (Status)) {
    Status = CleanupStatus;
  }

  if (EFI_ERROR (Status)) {
    if (NewTable != NULL) {
      FreePool (NewTable);
    }

    return Status;
  }

  *Table = NewTable;
  return EFI_SUCCESS;
}
