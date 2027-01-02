/** @file
  Alioth VMM platform initialization operations.

  Copyright (c) 2026, Google LLC. All rights reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include <PiPei.h>

#include <IndustryStandard/Alioth.h>
#include <Library/DebugLib.h>
#include <Library/HobLib.h>
#include <Library/IoLib.h>
#include <Library/PcdLib.h>

#include "PlatformInitInternal.h"

STATIC
VOID
EFIAPI
AliothUc32BaseInit (
  IN OUT EFI_HOB_PLATFORM_INFO  *PlatformInfoHob
  )
{
  PlatformInfoHob->Uc32Size = ALIOTH_MMIO_32_SIZE;
  PlatformInfoHob->Uc32Base = ALIOTH_MMIO_32_BASE;
}

STATIC
VOID
EFIAPI
AliothMemMapInit (
  IN OUT EFI_HOB_PLATFORM_INFO  *PlatformInfoHob
  )
{
  UINT64  PciExBarBase;
  UINT32  PciBase;
  UINT32  PciSize;

  PlatformGetSystemMemorySizeBelow4gb (PlatformInfoHob);
  PciBase      = PlatformInfoHob->Uc32Base;
  PciExBarBase = PcdGet64 (PcdPciExpressBaseAddress);
  ASSERT (PlatformInfoHob->LowMemory <= PciBase);
  ASSERT (PciBase <= PciExBarBase);
  ASSERT (PciExBarBase <= MAX_UINT32 - SIZE_256MB);
  PciSize = (UINT32)(PciExBarBase - PciBase);

  PlatformAddIoMemoryBaseSizeHob (PciBase, PciSize);

  PlatformInfoHob->PcdPciMmio32Base = ALIOTH_PCIE_MMIO_32_NON_PREF_BASE;
  PlatformInfoHob->PcdPciMmio32Size = ALIOTH_PCIE_MMIO_32_NON_PREF_SIZE;

  PlatformAddIoMemoryBaseSizeHob (0xFEC00000, SIZE_4KB);      // io-apic
  PlatformAddIoMemoryBaseSizeHob (0xFED00000, SIZE_4KB);      // hpet
  PlatformAddIoMemoryBaseSizeHob (0xFED40000, SIZE_4KB * 16); // tpm

  PlatformAddReservedMemoryBaseSizeHob (PciExBarBase, SIZE_256MB, FALSE);
  BuildMemoryAllocationHob (
    PciExBarBase,
    SIZE_256MB,
    EfiReservedMemoryType
    );

  PlatformAddIoMemoryBaseSizeHob (PcdGet32 (PcdCpuLocalApicBaseAddress), SIZE_1MB);

  BuildResourceDescriptorHob (
    EFI_RESOURCE_IO,
    EFI_RESOURCE_ATTRIBUTE_PRESENT     |
    EFI_RESOURCE_ATTRIBUTE_INITIALIZED,
    0x1000,
    0xF000
    );

  PlatformInfoHob->PcdPciIoBase = 0x1000;
  PlatformInfoHob->PcdPciIoSize = 0xF000;
}

STATIC
VOID
EFIAPI
AliothMiscInit (
  IN OUT EFI_HOB_PLATFORM_INFO  *PlatformInfoHob
  )
{
  //
  // Disable A20 Mask
  //
  IoOr8 (0x92, BIT1);
}

CONST PLATFORM_INIT_OPS  mAliothOps = {
  .Name             = "Alioth",
  .UseMtrr          = FALSE,
  .HasPciExpress    = TRUE,
  .ScanE820         = NULL,
  .AddressWidthInit = NULL,
  .Uc32BaseInit     = AliothUc32BaseInit,
  .MemMapInit       = AliothMemMapInit,
  .MiscInit         = AliothMiscInit,
  .GetCpuHpBase     = NULL,
};
