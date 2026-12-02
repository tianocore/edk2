/** @file
  Generate a legacy MP table from the MicroVM device tree.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Uefi.h>
#include <IndustryStandard/LegacyBiosMpTable.h>
#include <IndustryStandard/Microvm.h>
#include <IndustryStandard/QemuFwCfg.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/FdtLib.h>
#include <Library/LocalApicLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/QemuFwCfgLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Protocol/FdtClient.h>
#include <Protocol/MpService.h>
#include <Register/Intel/Cpuid.h>

#define MP_TABLE_OEM_STRING         "OVMF        "
#define MP_TABLE_PRODUCT_ID_STRING  "000000000000"
#define APIC_VERSION                0x14
#define IOAPIC_NUM_PINS             24

STATIC
EFI_STATUS
GetIoApicCount (
  IN FDT_CLIENT_PROTOCOL  *FdtClient,
  OUT UINT8               *IoApicCount
  )
{
  EFI_STATUS    Status;
  UINT8         Count;
  INT32         Node;

  Count = 0;
  for (Status = FdtClient->FindCompatibleNode (
                             FdtClient,
                             "intel,ce4100-ioapic",
                             &Node
                             );
       !EFI_ERROR (Status);
       Status = FdtClient->FindNextCompatibleNode (
                             FdtClient,
                             "intel,ce4100-ioapic",
                             Node,
                             &Node
                             ))
  {
    if (Count == 0xff) {
      return EFI_UNSUPPORTED;
    }
    Count++;
  }
  if (Status != EFI_NOT_FOUND) {
    return Status;
  }
  *IoApicCount = Count;
  return EFI_SUCCESS;
}

STATIC
EFI_STATUS
BuildIoApicEntries (
  IN FDT_CLIENT_PROTOCOL                *FdtClient,
  IN UINT8                              IoApicCount,
  OUT EFI_LEGACY_MP_TABLE_ENTRY_IOAPIC  *IoApicEntries
  )
{
  EFI_STATUS                        Status;
  EFI_STATUS                        FindStatus;
  UINT8                             Index;
  INT32                             Node;
  CONST UINT64                      *Reg;
  UINT32                            PropertySize;
  UINT64                            Address;
  EFI_LEGACY_MP_TABLE_ENTRY_IOAPIC  *IoApicEntry;

  Index = 0;
  for (FindStatus = FdtClient->FindCompatibleNode (
                                 FdtClient,
                                 "intel,ce4100-ioapic",
                                 &Node
                                 );
       !EFI_ERROR (FindStatus);
       FindStatus = FdtClient->FindNextCompatibleNode (
                                 FdtClient,
                                 "intel,ce4100-ioapic",
                                 Node,
                                 &Node
                                 ))
  {
    Status = FdtClient->GetNodeProperty (
                          FdtClient,
                          Node,
                          "reg",
                          (CONST VOID **)&Reg,
                          &PropertySize
                          );
    if (EFI_ERROR (Status)) {
      return Status;
    }
    if (PropertySize != 2 * sizeof (UINT64)) {
      return EFI_INVALID_PARAMETER;
    }
    Address = Fdt64ToCpu (ReadUnaligned64 (&Reg[0]));
    if (Address > MAX_UINT32) {
      return EFI_UNSUPPORTED;
    }

    if (Index >= IoApicCount) {
      return EFI_INVALID_PARAMETER;
    }
    IoApicEntry                = &IoApicEntries[Index];
    IoApicEntry->EntryType     = EFI_LEGACY_MP_TABLE_ENTRY_TYPE_IOAPIC;
    IoApicEntry->Id            = Index;
    IoApicEntry->Ver           = APIC_VERSION;
    IoApicEntry->Flags.Enabled = 1;
    IoApicEntry->Address       = (UINT32)Address;
    Index++;
  }

  if (FindStatus != EFI_NOT_FOUND) {
    return FindStatus;
  }

  return EFI_SUCCESS;
}

STATIC
EFI_STATUS
FixupVirtioInterrupts (
  IN FDT_CLIENT_PROTOCOL               *FdtClient,
  IN EFI_LEGACY_MP_TABLE_ENTRY_IO_INT  *IoIntEntries,
  IN UINT8                             IoApicCount,
  IN BOOLEAN                           Irq0Override
  )
{
  EFI_STATUS    Status;
  EFI_STATUS    FindVirtioStatus;
  EFI_STATUS    FindIoApicStatus;
  INT32         VirtioNode;
  INT32         IoApicNode;
  CONST UINT32  *Property;
  UINT32        PropertySize;
  BOOLEAN       Found;
  UINTN         IoIntEntryIndex;
  UINT32        Phandle;
  UINT32        Irq;

  for (FindVirtioStatus = FdtClient->FindCompatibleNode (
                                       FdtClient,
                                       "virtio,mmio",
                                       &VirtioNode
                                       );
       !EFI_ERROR (FindVirtioStatus);
       FindVirtioStatus = FdtClient->FindNextCompatibleNode (
                                       FdtClient,
                                       "virtio,mmio",
                                       VirtioNode,
                                       &VirtioNode
                                       ))
  {
    Status = FdtClient->GetNodeProperty (
                          FdtClient,
                          VirtioNode,
                          "interrupt-parent",
                          (CONST VOID **)&Property,
                          &PropertySize
                          );
    if (EFI_ERROR (Status)) {
      return Status;
    }
    if (PropertySize != sizeof (UINT32)) {
      return EFI_INVALID_PARAMETER;
    }
    Phandle = Fdt32ToCpu (ReadUnaligned32 (&Property[0]));

    Status = FdtClient->GetNodeProperty (
                          FdtClient,
                          VirtioNode,
                          "interrupts",
                          (CONST VOID **)&Property,
                          &PropertySize
                          );
    if (EFI_ERROR (Status)) {
      return Status;
    }
    if (PropertySize != 2 * sizeof (UINT32)) {
      return EFI_INVALID_PARAMETER;
    }
    Irq = Fdt32ToCpu (ReadUnaligned32 (&Property[0]));

    Found           = FALSE;
    IoIntEntryIndex = Irq;
    for (FindIoApicStatus = FdtClient->FindCompatibleNode (
                                         FdtClient,
                                         "intel,ce4100-ioapic",
                                         &IoApicNode
                                         );
         !EFI_ERROR (FindIoApicStatus);
         FindIoApicStatus = FdtClient->FindNextCompatibleNode (
                                         FdtClient,
                                         "intel,ce4100-ioapic",
                                         IoApicNode,
                                         &IoApicNode
                                         ))
    {
      Status = FdtClient->GetNodeProperty (
                            FdtClient,
                            IoApicNode,
                            "phandle",
                            (CONST VOID **)&Property,
                            &PropertySize
                            );
      if (EFI_ERROR (Status)) {
        return Status;
      }
      if (PropertySize != sizeof (UINT32)) {
        return EFI_INVALID_PARAMETER;
      }
      if (Phandle == Fdt32ToCpu (ReadUnaligned32 (&Property[0]))) {
        Found = TRUE;
        break;
      }
      IoIntEntryIndex += IOAPIC_NUM_PINS;
    }
    if (!Found) {
      if (FindIoApicStatus != EFI_NOT_FOUND) {
        return FindIoApicStatus;
      }
      DEBUG ((
        DEBUG_WARN,
        "%a: Could not find I/O APIC with phandle %u\n",
        __func__,
        Phandle
        ));
      continue;
    }

    if (Irq0Override) {
      if (IoIntEntryIndex <= 2) {
        DEBUG ((
          DEBUG_WARN,
          "%a: Skipping MP table fix up for virtio-mmio device with invalid irq: \n",
          __func__,
          Irq
          ));
        continue;
      }
      // The entry for irq 2 was skipped
      IoIntEntryIndex--;
    }

    IoIntEntries[IoIntEntryIndex].Flags.Polarity = EfiLegacyMpTableEntryIoIntFlagsPolarityActiveHigh;
    IoIntEntries[IoIntEntryIndex].Flags.Trigger  = EfiLegacyMpTableEntryIoIntFlagsTriggerLevel;
  }

  if (FindVirtioStatus != EFI_NOT_FOUND) {
    return FindVirtioStatus;
  }

  return EFI_SUCCESS;
}

STATIC
EFI_STATUS
BuildMpTable (
  IN FDT_CLIENT_PROTOCOL       *FdtClient,
  IN EFI_MP_SERVICES_PROTOCOL  *MpServices,
  IN BOOLEAN                    Irq0Override
  )
{
  EFI_STATUS                            Status;
  EFI_PHYSICAL_ADDRESS                  LocalApicAddress;
  EFI_PHYSICAL_ADDRESS                  TableAddress;
  UINTN                                 NumberOfProcessors;
  UINTN                                 NumberOfEnabledProcessors;
  UINTN                                 MaxTableSize;
  UINTN                                 TablePages;
  UINTN                                 Index;
  UINT8                                 BspApicId;
  UINT16                                EntryCount;
  UINT8                                 IoApicCount;
  EFI_PROCESSOR_INFORMATION             ProcessorInfo;
  EFI_LEGACY_MP_TABLE_HEADER            *Header;
  EFI_LEGACY_MP_TABLE_ENTRY_PROCESSOR   *ProcessorEntry;
  EFI_LEGACY_MP_TABLE_ENTRY_BUS         *BusEntry;
  EFI_LEGACY_MP_TABLE_ENTRY_IOAPIC      *IoApicEntries;
  EFI_LEGACY_MP_TABLE_ENTRY_IO_INT      *IoIntEntries;
  EFI_LEGACY_MP_TABLE_ENTRY_IO_INT      *IoIntEntry;
  EFI_LEGACY_MP_TABLE_ENTRY_LOCAL_INT   *LocalIntEntry;
  EFI_LEGACY_MP_TABLE_FLOATING_POINTER  *Floating;
  UINT8                                 *TableCursor;
  CPUID_VERSION_INFO_EAX                CpuIdEax;
  CPUID_VERSION_INFO_EDX                CpuIdEdx;

  Status = MpServices->GetNumberOfProcessors (
                         MpServices,
                         &NumberOfProcessors,
                         &NumberOfEnabledProcessors
                         );
  if (EFI_ERROR (Status)) {
    return Status;
  }
  // 8-bit APIC ID with 0xff reserved for broadcast
  if (NumberOfProcessors > 0xff) {
    return EFI_UNSUPPORTED;
  }

  LocalApicAddress = GetLocalApicBaseAddress ();
  if (LocalApicAddress > MAX_UINT32) {
    return EFI_UNSUPPORTED;
  }

  AsmCpuid (CPUID_VERSION_INFO, &CpuIdEax.Uint32, NULL, NULL, &CpuIdEdx.Uint32);

  Status = GetIoApicCount (FdtClient, &IoApicCount);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  MaxTableSize = sizeof (*Header) +
                 NumberOfProcessors * sizeof (*ProcessorEntry) +
                 sizeof (*BusEntry) +
                 IoApicCount * sizeof (*IoApicEntries) +
                 IoApicCount * IOAPIC_NUM_PINS * sizeof (*IoIntEntry) +
                 2 * sizeof (*LocalIntEntry);
  // The table length field is 16-bit
  if (MaxTableSize > MAX_UINT16) {
    return EFI_UNSUPPORTED;
  }

  // The floating pointer uses a 32-bit address field
  TableAddress = MAX_UINT32;
  TablePages   = EFI_SIZE_TO_PAGES (MaxTableSize),
  Status       = gBS->AllocatePages (
                        AllocateMaxAddress,
                        EfiReservedMemoryType,
                        TablePages,
                        &TableAddress
                        );
  if (EFI_ERROR (Status)) {
    return Status;
  }
  TableCursor = (UINT8 *)(UINTN)TableAddress;
  ZeroMem (TableCursor, MaxTableSize);

  Header                   = (EFI_LEGACY_MP_TABLE_HEADER *)TableCursor;
  TableCursor             += sizeof (*Header);
  Header->Signature        = EFI_LEGACY_MP_TABLE_HEADER_SIGNATURE;
  Header->SpecRev          = EFI_LEGACY_MP_TABLE_REV_1_4;
  Header->LocalApicAddress = (UINT32)LocalApicAddress;
  CopyMem (Header->OemId, MP_TABLE_OEM_STRING, sizeof (Header->OemId));
  CopyMem (Header->OemProductId, MP_TABLE_PRODUCT_ID_STRING, sizeof (Header->OemProductId));

  EntryCount = 0;

  // Add the processor entries and find out BSP's APIC ID
  BspApicId = 0xff;
  for (Index = 0; Index < NumberOfProcessors; Index++) {
    Status = MpServices->GetProcessorInfo (MpServices, Index, &ProcessorInfo);
    if (EFI_ERROR (Status)) {
      goto Cleanup;
    }
    if (ProcessorInfo.ProcessorId >= 0xff) {
      Status = EFI_UNSUPPORTED;
      goto Cleanup;
    }
    if ((ProcessorInfo.StatusFlag & PROCESSOR_AS_BSP_BIT) != 0) {
      BspApicId = (UINT8)ProcessorInfo.ProcessorId;
    }

    ProcessorEntry = (EFI_LEGACY_MP_TABLE_ENTRY_PROCESSOR *)TableCursor;
    TableCursor   += sizeof (*ProcessorEntry);
    EntryCount++;
    ProcessorEntry->EntryType          = EFI_LEGACY_MP_TABLE_ENTRY_TYPE_PROCESSOR;
    ProcessorEntry->Id                 = (UINT8)ProcessorInfo.ProcessorId;
    ProcessorEntry->Ver                = APIC_VERSION;
    ProcessorEntry->Flags.Bsp          = (ProcessorInfo.StatusFlag & PROCESSOR_AS_BSP_BIT) != 0;
    ProcessorEntry->Flags.Enabled      = (ProcessorInfo.StatusFlag & PROCESSOR_ENABLED_BIT) != 0;
    ProcessorEntry->Signature.Stepping = CpuIdEax.Bits.SteppingId;
    ProcessorEntry->Signature.Model    = CpuIdEax.Bits.Model;
    ProcessorEntry->Signature.Family   = CpuIdEax.Bits.FamilyId;
    ProcessorEntry->Features.Fpu       = CpuIdEdx.Bits.FPU;
    ProcessorEntry->Features.Mce       = CpuIdEdx.Bits.MCE;
    ProcessorEntry->Features.Cx8       = CpuIdEdx.Bits.CX8;
    ProcessorEntry->Features.Apic      = CpuIdEdx.Bits.APIC;
  }
  if (BspApicId == 0xff) {
    Status = EFI_UNSUPPORTED;
    goto Cleanup;
  }

  // Add the ISA bus
  BusEntry     = (EFI_LEGACY_MP_TABLE_ENTRY_BUS *)TableCursor;
  TableCursor += sizeof (*BusEntry);
  EntryCount++;
  BusEntry->EntryType = EFI_LEGACY_MP_TABLE_ENTRY_TYPE_BUS;
  BusEntry->Id        = 0;
  CopyMem (BusEntry->TypeString, EFI_LEGACY_MP_TABLE_ENTRY_BUS_STRING_ISA, sizeof (BusEntry->TypeString));

  // Add IO APIC entries
  IoApicEntries = (EFI_LEGACY_MP_TABLE_ENTRY_IOAPIC *)TableCursor;
  Status        = BuildIoApicEntries(FdtClient, IoApicCount, IoApicEntries);
  if (EFI_ERROR (Status)) {
    goto Cleanup;
  }
  TableCursor += IoApicCount * sizeof (*IoApicEntries);
  EntryCount  += IoApicCount;

  // Add IO interrupts
  IoIntEntries = (EFI_LEGACY_MP_TABLE_ENTRY_IO_INT *)TableCursor;
  for (Index = 0; Index < (UINTN)IoApicCount * IOAPIC_NUM_PINS; Index++) {
    if (Irq0Override && (Index == 2)) {
      continue;
    }

    IoIntEntry   = (EFI_LEGACY_MP_TABLE_ENTRY_IO_INT *)TableCursor;
    TableCursor += sizeof (*IoIntEntry);
    EntryCount++;
    IoIntEntry->EntryType         = EFI_LEGACY_MP_TABLE_ENTRY_TYPE_IO_INT;
    IoIntEntry->IntType           = EfiLegacyMpTableEntryIoIntTypeInt;
    IoIntEntry->SourceBusId       = 0;
    IoIntEntry->SourceBusIrq.byte = (UINT8)Index;
    IoIntEntry->DestApicId        = (UINT8)(Index / IOAPIC_NUM_PINS);

    if (Irq0Override && (Index == 0)) {
      IoIntEntry->DestApicIntIn = 2;
    } else {
      IoIntEntry->DestApicIntIn = (UINT8)(Index % IOAPIC_NUM_PINS);
    }
  }

  // Fix up the IO interrupt entries for virtio mmio devices
  Status = FixupVirtioInterrupts(FdtClient, IoIntEntries, IoApicCount, Irq0Override);
  if (EFI_ERROR (Status)) {
    goto Cleanup;
  }

  // Add the conventional ExtINT and NMI entries
  // They are not actually consume by Linux
  LocalIntEntry = (EFI_LEGACY_MP_TABLE_ENTRY_LOCAL_INT *)TableCursor;
  TableCursor  += sizeof (*LocalIntEntry);
  EntryCount++;
  LocalIntEntry->EntryType         = EFI_LEGACY_MP_TABLE_ENTRY_TYPE_LOCAL_INT;
  LocalIntEntry->IntType           = EfiLegacyMpTableEntryLocalIntTypeExtInt;
  LocalIntEntry->SourceBusId       = 0;
  LocalIntEntry->SourceBusIrq.byte = 0;
  LocalIntEntry->DestApicId        = BspApicId;
  LocalIntEntry->DestApicIntIn     = 0;

  LocalIntEntry = (EFI_LEGACY_MP_TABLE_ENTRY_LOCAL_INT *)TableCursor;
  TableCursor  += sizeof (*LocalIntEntry);
  EntryCount++;
  LocalIntEntry->EntryType         = EFI_LEGACY_MP_TABLE_ENTRY_TYPE_LOCAL_INT;
  LocalIntEntry->IntType           = EfiLegacyMpTableEntryLocalIntTypeNmi;
  LocalIntEntry->SourceBusId       = 0;
  LocalIntEntry->SourceBusIrq.byte = 0;
  LocalIntEntry->DestApicId        = 0xff;
  LocalIntEntry->DestApicIntIn     = 1;

  // Fill in the remaining fields in the header
  Header->BaseTableLength = (UINT16)(TableCursor - (CONST UINT8 *)(UINTN)TableAddress);
  Header->EntryCount      = EntryCount;
  Header->Checksum        = CalculateCheckSum8 ((CONST UINT8 *)Header, Header->BaseTableLength);

  // Put the floating pointer structure at the conventional EBDA address, which we already reserved in the PEI phase
  // Linux explicitly scans this hardcoded area (arch/x86/kernel/mpparse.c)
  Floating = (EFI_LEGACY_MP_TABLE_FLOATING_POINTER *)(UINTN)MICROVM_MP_FLOATING_ADDRESS;
  ZeroMem (Floating, sizeof (*Floating));
  Floating->Signature       = EFI_LEGACY_MP_TABLE_FLOATING_POINTER_SIGNATURE;
  Floating->PhysicalAddress = (UINT32)TableAddress;
  Floating->Length          = sizeof (*Floating) / 16;
  Floating->SpecRev         = EFI_LEGACY_MP_TABLE_REV_1_4;
  Floating->Checksum        = CalculateCheckSum8 ((CONST UINT8 *)Floating, sizeof (*Floating));

  DEBUG ((
    DEBUG_INFO,
    "%a: %u processors, %u I/O APICs, table at 0x%x (%u bytes)\n",
    __func__,
    (UINT32)NumberOfProcessors,
    IoApicCount,
    (UINT32)TableAddress,
    Header->BaseTableLength
    ));

Cleanup:
  if (EFI_ERROR (Status)) {
    gBS->FreePages (TableAddress, TablePages);
  }

  return Status;
}

EFI_STATUS
EFIAPI
InitializeMicrovmMpTableDxe (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS                Status;
  FDT_CLIENT_PROTOCOL       *FdtClient;
  EFI_MP_SERVICES_PROTOCOL  *MpServices;
  BOOLEAN                   Irq0Override;

  Status = gBS->LocateProtocol (
                  &gFdtClientProtocolGuid,
                  NULL,
                  (VOID **)&FdtClient
                  );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = gBS->LocateProtocol (
                  &gEfiMpServiceProtocolGuid,
                  NULL,
                  (VOID **)&MpServices
                  );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  if (!QemuFwCfgIsAvailable ()) {
    return EFI_UNSUPPORTED;
  }
  QemuFwCfgSelectItem (QemuFwCfgItemX86Irq0Override);
  Irq0Override = QemuFwCfgRead32 () != 0;

  Status = BuildMpTable (FdtClient, MpServices, Irq0Override);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "%a: MP table generation failed: %r\n", __func__, Status));
  }
  return Status;
}
