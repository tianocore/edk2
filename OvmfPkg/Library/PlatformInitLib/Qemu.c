/** @file
  QEMU (i440fx and Q35) platform initialization operations.

  Copyright (c) 2006 - 2024, Intel Corporation. All rights reserved.<BR>
  Copyright (c) 2011, Andrei Warkentin <andreiw@motorola.com>

  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include <PiPei.h>

#include <IndustryStandard/I440FxPiix4.h>
#include <IndustryStandard/Pci22.h>
#include <IndustryStandard/Q35MchIch9.h>
#include <IndustryStandard/QemuCpuHotplug.h>
#include <Library/BaseLib.h>
#include <Library/DebugLib.h>
#include <Library/HobLib.h>
#include <Library/IoLib.h>
#include <Library/PcdLib.h>
#include <Library/PciLib.h>
#include <OvmfPlatforms.h>

#include "PlatformInitInternal.h"

STATIC
VOID
EFIAPI
QemuUc32BaseInit (
  IN OUT EFI_HOB_PLATFORM_INFO  *PlatformInfoHob
  )
{
  ASSERT (
    PlatformInfoHob->HostBridgeDevId == INTEL_Q35_MCH_DEVICE_ID ||
    PlatformInfoHob->HostBridgeDevId == INTEL_82441_DEVICE_ID
    );

  PlatformGetSystemMemorySizeBelow4gb (PlatformInfoHob);

  if (PlatformInfoHob->HostBridgeDevId == INTEL_Q35_MCH_DEVICE_ID) {
    ASSERT (PcdGet64 (PcdPciExpressBaseAddress) <= MAX_UINT32);
    ASSERT (PcdGet64 (PcdPciExpressBaseAddress) >= PlatformInfoHob->LowMemory);
  }

  //
  // Start with the [LowerMemorySize, 4GB) range. Make sure one
  // variable MTRR suffices by truncating the size to a whole power of two,
  // while keeping the end affixed to 4GB. This will round the base up.
  //
  PlatformInfoHob->Uc32Size = GetPowerOfTwo32 ((UINT32)(SIZE_4GB - PlatformInfoHob->LowMemory));
  PlatformInfoHob->Uc32Base = (UINT32)(SIZE_4GB - PlatformInfoHob->Uc32Size);
  //
  // Assuming that LowerMemorySize is at least 1 byte, Uc32Size is at most 2GB.
  // Therefore Uc32Base is at least 2GB.
  //
  ASSERT (PlatformInfoHob->Uc32Base >= BASE_2GB);

  if (PlatformInfoHob->Uc32Base != PlatformInfoHob->LowMemory) {
    DEBUG ((
      DEBUG_VERBOSE,
      "%a: rounded UC32 base from 0x%x up to 0x%x, for "
      "an UC32 size of 0x%x\n",
      __func__,
      PlatformInfoHob->LowMemory,
      PlatformInfoHob->Uc32Base,
      PlatformInfoHob->Uc32Size
      ));
  }
}

STATIC
VOID
QemuMemMapInitCommon (
  IN OUT EFI_HOB_PLATFORM_INFO  *PlatformInfoHob,
  IN     UINT32                 PciBase,
  IN     UINT32                 PciSize,
  IN     UINT64                 PciIoBase,
  IN     UINT64                 PciIoSize
  )
{
  PlatformAddIoMemoryBaseSizeHob (PciBase, PciSize);

  PlatformInfoHob->PcdPciMmio32Base = PciBase;
  PlatformInfoHob->PcdPciMmio32Size = PciSize;

  PlatformAddIoMemoryBaseSizeHob (0xFEC00000, SIZE_4KB);      // io-apic
  PlatformAddIoMemoryBaseSizeHob (0xFED00000, SIZE_4KB);      // hpet
  PlatformAddIoMemoryBaseSizeHob (0xFED40000, SIZE_4KB * 16); // tpm
  PlatformAddIoMemoryBaseSizeHob (PcdGet32 (PcdCpuLocalApicBaseAddress), SIZE_1MB);

  //
  // Add PCI IO Port space available for PCI resource allocations.
  //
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
QemuI440fxMemMapInit (
  IN OUT EFI_HOB_PLATFORM_INFO  *PlatformInfoHob
  )
{
  UINT32  PciBase;
  UINT32  PciSize;

  PlatformGetSystemMemorySizeBelow4gb (PlatformInfoHob);
  PciBase = PlatformInfoHob->Uc32Base;
  ASSERT (PlatformInfoHob->LowMemory <= PlatformInfoHob->Uc32Base);
  PciSize = 0xFC000000 - PciBase;

  QemuMemMapInitCommon (PlatformInfoHob, PciBase, PciSize, 0xC000, 0x4000);
}

STATIC
VOID
EFIAPI
QemuQ35MemMapInit (
  IN OUT EFI_HOB_PLATFORM_INFO  *PlatformInfoHob
  )
{
  UINT64  PciExBarBase;
  UINT32  PciBase;
  UINT32  PciSize;
  UINT64  PciIoBase;
  UINT64  PciIoSize;

  //
  // The MMCONFIG area is expected to fall between the top of low RAM and
  // the base of the 32-bit PCI host aperture.
  //
  PlatformGetSystemMemorySizeBelow4gb (PlatformInfoHob);
  PciBase      = PlatformInfoHob->Uc32Base;
  PciExBarBase = PcdGet64 (PcdPciExpressBaseAddress);
  ASSERT (PlatformInfoHob->LowMemory <= PciExBarBase);
  ASSERT (PciExBarBase <= MAX_UINT32 - SIZE_256MB);
  PciSize = (UINT32)(PciExBarBase - PciBase);

  PlatformAddIoMemoryBaseSizeHob (ICH9_ROOT_COMPLEX_BASE, SIZE_16KB);
  //
  // Note: there should be an
  //
  //   PlatformAddIoMemoryBaseSizeHob (PciExBarBase, SIZE_256MB);
  //
  // call below, just like the one above for RCBA. However, Linux insists
  // that the MMCONFIG area be marked in the E820 or UEFI memory map as
  // "reserved memory" -- Linux does not content itself with a simple gap
  // in the memory map wherever the MCFG ACPI table points to.
  //
  // This appears to be a safety measure. The PCI Firmware Specification
  // (rev 3.1) says in 4.1.2. "MCFG Table Description": "The resources can
  // *optionally* be returned in [...] EFIGetMemoryMap as reserved memory
  // [...]". (Emphasis added here.)
  //
  // Normally we add memory resource descriptor HOBs in
  // QemuInitializeRam(), and pre-allocate from those with memory
  // allocation HOBs in InitializeRamRegions(). However, the MMCONFIG area
  // is most definitely not RAM; so, as an exception, cover it with
  // uncacheable reserved memory right here.
  //
  PlatformAddReservedMemoryBaseSizeHob (PciExBarBase, SIZE_256MB, FALSE);
  BuildMemoryAllocationHob (
    PciExBarBase,
    SIZE_256MB,
    EfiReservedMemoryType
    );

  //
  // On Q35, the IO Port space is available for PCI resource allocations from
  // 0x6000 up.
  //
  PciIoBase = 0x6000;
  PciIoSize = 0xA000;
  ASSERT ((ICH9_PMBASE_VALUE & 0xF000) < PciIoBase);

  QemuMemMapInitCommon (PlatformInfoHob, PciBase, PciSize, PciIoBase, PciIoSize);
}

STATIC
VOID
PciExBarInitialization (
  VOID
  )
{
  union {
    UINT64    Uint64;
    UINT32    Uint32[2];
  } PciExBarBase;

  //
  // We only support the 256MB size for the MMCONFIG area:
  // 256 buses * 32 devices * 8 functions * 4096 bytes config space.
  //
  // The masks used below enforce the Q35 requirements that the MMCONFIG area
  // be (a) correctly aligned -- here at 256 MB --, (b) located under 64 GB.
  //
  // Note that (b) also ensures that the minimum address width we have
  // determined in AddressWidthInitialization(), i.e., 36 bits, will suffice
  // for DXE's page tables to cover the MMCONFIG area.
  //
  PciExBarBase.Uint64 = PcdGet64 (PcdPciExpressBaseAddress);
  ASSERT ((PciExBarBase.Uint32[1] & MCH_PCIEXBAR_HIGHMASK) == 0);
  ASSERT ((PciExBarBase.Uint32[0] & MCH_PCIEXBAR_LOWMASK) == 0);

  //
  // Clear the PCIEXBAREN bit first, before programming the high register.
  //
  PciWrite32 (DRAMC_REGISTER_Q35 (MCH_PCIEXBAR_LOW), 0);

  //
  // Program the high register. Then program the low register, setting the
  // MMCONFIG area size and enabling decoding at once.
  //
  PciWrite32 (DRAMC_REGISTER_Q35 (MCH_PCIEXBAR_HIGH), PciExBarBase.Uint32[1]);
  PciWrite32 (
    DRAMC_REGISTER_Q35 (MCH_PCIEXBAR_LOW),
    PciExBarBase.Uint32[0] | MCH_PCIEXBAR_BUS_FF | MCH_PCIEXBAR_EN
    );
}

STATIC
VOID
QemuPmbaInit (
  IN UINTN   PmCmd,
  IN UINTN   Pmba,
  IN UINT32  PmbaAndVal,
  IN UINT32  PmbaOrVal,
  IN UINTN   AcpiCtlReg,
  IN UINT8   AcpiEnBit
  )
{
  //
  // If the appropriate IOspace enable bit is set, assume the ACPI PMBA has
  // been configured and skip the setup here. This matches the logic in
  // AcpiTimerLibConstructor ().
  //
  if ((PciRead8 (AcpiCtlReg) & AcpiEnBit) == 0) {
    //
    // The PEI phase should be exited with fully accessible ACPI PM IO space:
    // 1. set PMBA
    //
    PciAndThenOr32 (Pmba, PmbaAndVal, PmbaOrVal);

    //
    // 2. set PCICMD/IOSE
    //
    PciOr8 (PmCmd, EFI_PCI_COMMAND_IO_SPACE);

    //
    // 3. set ACPI PM IO enable bit (PMREGMISC:PMIOSE or ACPI_CNTL:ACPI_EN)
    //
    PciOr8 (AcpiCtlReg, AcpiEnBit);
  }
}

STATIC
VOID
EFIAPI
QemuI440fxMiscInit (
  IN OUT EFI_HOB_PLATFORM_INFO  *PlatformInfoHob
  )
{
  //
  // Disable A20 Mask
  //
  IoOr8 (0x92, BIT1);

  QemuPmbaInit (
    POWER_MGMT_REGISTER_PIIX4 (PCI_COMMAND_OFFSET),
    POWER_MGMT_REGISTER_PIIX4 (PIIX4_PMBA),
    ~(UINT32)PIIX4_PMBA_MASK,
    PIIX4_PMBA_VALUE,
    POWER_MGMT_REGISTER_PIIX4 (PIIX4_PMREGMISC),
    PIIX4_PMREGMISC_PMIOSE
    );
}

STATIC
VOID
EFIAPI
QemuQ35MiscInit (
  IN OUT EFI_HOB_PLATFORM_INFO  *PlatformInfoHob
  )
{
  //
  // Disable A20 Mask
  //
  IoOr8 (0x92, BIT1);

  QemuPmbaInit (
    POWER_MGMT_REGISTER_Q35 (PCI_COMMAND_OFFSET),
    POWER_MGMT_REGISTER_Q35 (ICH9_PMBASE),
    ~(UINT32)ICH9_PMBASE_MASK,
    ICH9_PMBASE_VALUE,
    POWER_MGMT_REGISTER_Q35 (ICH9_ACPI_CNTL),
    ICH9_ACPI_CNTL_ACPI_EN
    );

  //
  // Set Root Complex Register Block BAR
  //
  PciWrite32 (
    POWER_MGMT_REGISTER_Q35 (ICH9_RCBA),
    ICH9_ROOT_COMPLEX_BASE | ICH9_RCBA_EN
    );

  //
  // Set PCI Express Register Range Base Address
  //
  PciExBarInitialization ();
}

STATIC
UINTN
EFIAPI
QemuI440fxGetCpuHpBase (
  IN EFI_HOB_PLATFORM_INFO  *PlatformInfoHob
  )
{
  return PIIX4_CPU_HOTPLUG_BASE;
}

STATIC
UINTN
EFIAPI
QemuQ35GetCpuHpBase (
  IN EFI_HOB_PLATFORM_INFO  *PlatformInfoHob
  )
{
  return ICH9_CPU_HOTPLUG_BASE;
}

CONST PLATFORM_INIT_OPS  mQemuI440fxOps = {
  .Name             = "QEMU i440fx",
  .UseMtrr          = TRUE,
  .HasPciExpress    = FALSE,
  .ScanE820         = NULL,
  .AddressWidthInit = NULL,
  .Uc32BaseInit     = QemuUc32BaseInit,
  .MemMapInit       = QemuI440fxMemMapInit,
  .MiscInit         = QemuI440fxMiscInit,
  .GetCpuHpBase     = QemuI440fxGetCpuHpBase,
};

CONST PLATFORM_INIT_OPS  mQemuQ35Ops = {
  .Name             = "QEMU Q35",
  .UseMtrr          = TRUE,
  .HasPciExpress    = TRUE,
  .ScanE820         = NULL,
  .AddressWidthInit = NULL,
  .Uc32BaseInit     = QemuUc32BaseInit,
  .MemMapInit       = QemuQ35MemMapInit,
  .MiscInit         = QemuQ35MiscInit,
  .GetCpuHpBase     = QemuQ35GetCpuHpBase,
};
