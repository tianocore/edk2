/** @file
  Cloud Hypervisor platform initialization operations.

  Copyright (c) 2021 - 2024, Intel Corporation. All rights reserved.<BR>
  Copyright (c) 2026, Google LLC. All rights reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include <PiPei.h>

#include <IndustryStandard/CloudHv.h>
#include <IndustryStandard/E820.h>
#include <IndustryStandard/Xen/arch-x86/hvm/start_info.h>
#include <Library/DebugLib.h>
#include <Library/HobLib.h>
#include <Library/PcdLib.h>

#include "PlatformInitInternal.h"

/**
  Returns PVH memmap.

  @param[out] Entries   Pointer to PVH memmap.
  @param[out] Count     Number of entries.

  @retval EFI_SUCCESS    PVH memmap entries retrieved.
  @retval EFI_NOT_FOUND  No valid PVH start_info present.
**/
STATIC
EFI_STATUS
GetPvhMemmapEntries (
  OUT struct hvm_memmap_table_entry  **Entries,
  OUT UINT32                         *Count
  )
{
  UINT32                 *PVHResetVectorData;
  struct hvm_start_info  *pvh_start_info;

  PVHResetVectorData = (VOID *)(UINTN)PcdGet32 (PcdXenPvhStartOfDayStructPtr);
  if (PVHResetVectorData == NULL) {
    return EFI_NOT_FOUND;
  }

  pvh_start_info = (struct hvm_start_info *)(UINTN)PVHResetVectorData[0];
  if ((pvh_start_info == NULL) ||
      (pvh_start_info->magic != XEN_HVM_START_MAGIC_VALUE))
  {
    return EFI_NOT_FOUND;
  }

  *Entries = (struct hvm_memmap_table_entry *)(UINTN)pvh_start_info->memmap_paddr;
  *Count   = pvh_start_info->memmap_entries;

  return EFI_SUCCESS;
}

STATIC
EFI_STATUS
EFIAPI
CloudHvScanE820 (
  IN     E820_SCAN_CALLBACK     Callback,
  IN OUT EFI_HOB_PLATFORM_INFO  *PlatformInfoHob
  )
{
  struct hvm_memmap_table_entry  *Memmap;
  UINT32                         MemmapEntriesCount;
  struct hvm_memmap_table_entry  *Entry;
  EFI_E820_ENTRY64               E820Entry;
  EFI_STATUS                     Status;
  UINT32                         Loop;

  Status = GetPvhMemmapEntries (&Memmap, &MemmapEntriesCount);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  for (Loop = 0; Loop < MemmapEntriesCount; Loop++) {
    Entry = Memmap + Loop;

    if (Entry->type == XEN_HVM_MEMMAP_TYPE_RAM) {
      E820Entry.BaseAddr = Entry->addr;
      E820Entry.Length   = Entry->size;
      E820Entry.Type     = Entry->type;
      Callback (&E820Entry, PlatformInfoHob);
    }
  }

  return EFI_SUCCESS;
}

STATIC
VOID
EFIAPI
CloudHvAddressWidthInit (
  IN OUT EFI_HOB_PLATFORM_INFO  *PlatformInfoHob
  )
{
  EFI_STATUS  Status;

  PlatformInfoHob->FirstNonAddress = BASE_4GB;
  Status                           = PlatformScanE820 (PlatformGetFirstNonAddressCB, PlatformInfoHob);
  if (EFI_ERROR (Status)) {
    PlatformInfoHob->FirstNonAddress = BASE_4GB + PlatformGetSystemMemorySizeAbove4gb ();
  }

  PlatformInfoHob->PcdPciMmio64Base = PlatformInfoHob->FirstNonAddress;
  PlatformAddressWidthFromCpuid (PlatformInfoHob, FALSE);
  PlatformInfoHob->PcdPciMmio64Size = PlatformInfoHob->FirstNonAddress - PlatformInfoHob->PcdPciMmio64Base;
}

STATIC
VOID
EFIAPI
CloudHvUc32BaseInit (
  IN OUT EFI_HOB_PLATFORM_INFO  *PlatformInfoHob
  )
{
  PlatformInfoHob->Uc32Size = CLOUDHV_MMIO_HOLE_SIZE;
  PlatformInfoHob->Uc32Base = CLOUDHV_MMIO_HOLE_ADDRESS;
}

STATIC
VOID
EFIAPI
CloudHvMemMapInit (
  IN OUT EFI_HOB_PLATFORM_INFO  *PlatformInfoHob
  )
{
  UINT32  PciBase;
  UINT32  PciSize;
  UINT64  PciIoBase;
  UINT64  PciIoSize;

  PlatformGetSystemMemorySizeBelow4gb (PlatformInfoHob);
  PciBase = PlatformInfoHob->Uc32Base;
  ASSERT (PlatformInfoHob->LowMemory <= PlatformInfoHob->Uc32Base);
  PciSize = 0xFC000000 - PciBase;

  PlatformAddIoMemoryBaseSizeHob (PciBase, PciSize);

  PlatformInfoHob->PcdPciMmio32Base = PciBase;
  PlatformInfoHob->PcdPciMmio32Size = PciSize;

  PlatformAddIoMemoryBaseSizeHob (0xFEC00000, SIZE_4KB);      // io-apic
  PlatformAddIoMemoryBaseSizeHob (0xFED00000, SIZE_4KB);      // hpet
  PlatformAddIoMemoryBaseSizeHob (0xFED40000, SIZE_4KB * 16); // tpm
  PlatformAddIoMemoryBaseSizeHob (PcdGet32 (PcdCpuLocalApicBaseAddress), SIZE_1MB);

  PciIoBase = 0xC000;
  PciIoSize = 0x4000;
  BuildResourceDescriptorHob (
    EFI_RESOURCE_IO,
    EFI_RESOURCE_ATTRIBUTE_PRESENT     |
    EFI_RESOURCE_ATTRIBUTE_INITIALIZED,
    PciIoBase,
    PciIoSize
    );

  PlatformInfoHob->PcdPciIoBase = PciIoBase;
  PlatformInfoHob->PcdPciIoSize = PciIoSize;
}

STATIC
VOID
EFIAPI
CloudHvMiscInit (
  IN OUT EFI_HOB_PLATFORM_INFO  *PlatformInfoHob
  )
{
  DEBUG ((DEBUG_INFO, "%a: Cloud Hypervisor is done.\n", __func__));
}

CONST PLATFORM_INIT_OPS  mCloudHvOps = {
  .Name             = "Cloud Hypervisor",
  .UseMtrr          = FALSE,
  .HasPciExpress    = FALSE,
  .ScanE820         = CloudHvScanE820,
  .AddressWidthInit = CloudHvAddressWidthInit,
  .Uc32BaseInit     = CloudHvUc32BaseInit,
  .MemMapInit       = CloudHvMemMapInit,
  .MiscInit         = CloudHvMiscInit,
  .GetCpuHpBase     = NULL,
};
