/** @file
  Build the initial HOB list for the RISC-V Standalone MM Foundation.

Copyright (c) 2006 - 2014, Intel Corporation. All rights reserved.<BR>
Copyright (c) 2017 - 2018, ARM Limited. All rights reserved.<BR>
Copyright (c) 2023, Ventana Micro System Inc. All rights reserved.<BR>
Copyright (c) 2023, Intel Corporation. All rights reserved.<BR>
Copyright (c) 2025, Rivos Inc. All rights reserved.<BR>
Copyright (c) 2026, American Megatrends International LLC. All rights reserved.<BR>

SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include <PiMm.h>
#include <PiPei.h>
#include <Guid/MmramMemoryReserve.h>
#include <Guid/MpInformation.h>
#include <Library/BaseMemoryLib.h>
#include "StandaloneMmCoreEntryPoint.h"

/**
  Append a GUID HOB before handing the read-only list to the MM Core.

  @param[in,out] HobStart    Handoff information table for the initial list.
  @param[in]     Guid        GUID identifying the HOB.
  @param[in]     DataLength  Size of the payload in bytes.

  @return The zeroed payload, or NULL if the HOB and end marker do not fit.
**/
STATIC
VOID *
AppendGuidHob (
  IN OUT EFI_HOB_HANDOFF_INFO_TABLE  *HobStart,
  IN     CONST EFI_GUID              *Guid,
  IN     UINTN                       DataLength
  )
{
  EFI_HOB_GUID_TYPE  *Hob;
  UINTN              HobLength;

  if (DataLength > MAX_UINT16 - sizeof (*Hob) - 7) {
    return NULL;
  }

  HobLength = ALIGN_VALUE (sizeof (*Hob) + DataLength, 8);
  if (HobLength + sizeof (EFI_HOB_GENERIC_HEADER) > HobStart->EfiFreeMemoryTop - HobStart->EfiEndOfHobList) {
    return NULL;
  }

  Hob = (EFI_HOB_GUID_TYPE *)(UINTN)HobStart->EfiEndOfHobList;
  ZeroMem (Hob, HobLength);
  Hob->Header.HobType   = EFI_HOB_TYPE_GUID_EXTENSION;
  Hob->Header.HobLength = (UINT16)HobLength;
  CopyGuid (&Hob->Name, Guid);
  HobStart->EfiEndOfHobList += HobLength;
  return Hob + 1;
}

/**
  Populates the MP information HOB data structure with processor information.

  @param[out] MpInformationHobData  Pointer to the MP information HOB data structure
  @param[in]  PayloadBootInfo       Boot information containing processor details
**/
STATIC
VOID
PopulateMpInformation (
  OUT MP_INFORMATION_HOB_DATA   *MpInformationHobData,
  IN  CONST RISCV_MM_BOOT_INFO  *PayloadBootInfo
  )
{
  EFI_PROCESSOR_INFORMATION  *ProcInfoBuffer;
  CONST RISCV_MM_CPU_INFO    *CpuInfo;
  UINT32                     Index;
  UINT32                     Flags;

  MpInformationHobData->NumberOfProcessors        = PayloadBootInfo->NumCpus;
  MpInformationHobData->NumberOfEnabledProcessors = PayloadBootInfo->NumCpus;
  ProcInfoBuffer                                  = MpInformationHobData->ProcessorInfoBuffer;
  CpuInfo                                         = &(PayloadBootInfo->CpuInfo);

  for (Index = 0; Index < PayloadBootInfo->NumCpus; Index++) {
    ProcInfoBuffer[Index].ProcessorId      = CpuInfo[Index].ProcessorId;
    ProcInfoBuffer[Index].Location.Package = CpuInfo[Index].Package;
    ProcInfoBuffer[Index].Location.Core    = CpuInfo[Index].Core;
    ProcInfoBuffer[Index].Location.Thread  = 0;

    Flags = PROCESSOR_ENABLED_BIT | PROCESSOR_HEALTH_STATUS_BIT;
    if ((CpuInfo[Index].Flags & CPU_INFO_FLAG_PRIMARY_CPU) != 0) {
      Flags |= PROCESSOR_AS_BSP_BIT;
    }

    ProcInfoBuffer[Index].StatusFlag = Flags;
  }
}

/**
  Populates the MMRAM ranges descriptor array with memory region information.

  @param[out] MmramRanges      Array of MMRAM descriptors to populate
  @param[in]  PayloadBootInfo  Boot information containing memory region details
  @param[in]  HobStart         Pointer to the HOB list

  @retval EFI_SUCCESS           MMRAM ranges were populated successfully
  @retval EFI_INVALID_PARAMETER Number of memory regions is not equal to expected number
**/
STATIC
EFI_STATUS
PopulateMmramRanges (
  OUT EFI_MMRAM_DESCRIPTOR              *MmramRanges,
  IN  CONST RISCV_MM_BOOT_INFO          *PayloadBootInfo,
  IN  CONST EFI_HOB_HANDOFF_INFO_TABLE  *HobStart
  )
{
  if (PayloadBootInfo->NumMmMemRegions != 5) {
    return EFI_INVALID_PARAMETER;
  }

  // MM Image region
  MmramRanges[0].PhysicalStart = PayloadBootInfo->MmImageBase;
  MmramRanges[0].CpuStart      = PayloadBootInfo->MmImageBase;
  MmramRanges[0].PhysicalSize  = PayloadBootInfo->MmImageSize;
  MmramRanges[0].RegionState   = EFI_CACHEABLE | EFI_ALLOCATED;

  // NS communication buffer
  MmramRanges[1].PhysicalStart = PayloadBootInfo->MmNsCommBufBase;
  MmramRanges[1].CpuStart      = PayloadBootInfo->MmNsCommBufBase;
  MmramRanges[1].PhysicalSize  = PayloadBootInfo->MmNsCommBufSize;
  MmramRanges[1].RegionState   = EFI_CACHEABLE | EFI_ALLOCATED;

  // CPU stacks
  MmramRanges[2].PhysicalSize = PayloadBootInfo->MmPcpuStackSize * PayloadBootInfo->NumCpus;
  // BootInfo supplies the exclusive stack top, not the first byte of a stack.
  MmramRanges[2].PhysicalStart = PayloadBootInfo->MmStackBase - MmramRanges[2].PhysicalSize;
  MmramRanges[2].CpuStart      = MmramRanges[2].PhysicalStart;
  MmramRanges[2].RegionState   = EFI_CACHEABLE | EFI_ALLOCATED;

  // Allocated heap
  MmramRanges[3].PhysicalStart = (EFI_PHYSICAL_ADDRESS)(UINTN)HobStart;
  MmramRanges[3].CpuStart      = (EFI_PHYSICAL_ADDRESS)(UINTN)HobStart;
  MmramRanges[3].PhysicalSize  = HobStart->EfiFreeMemoryBottom - (EFI_PHYSICAL_ADDRESS)(UINTN)HobStart;
  MmramRanges[3].RegionState   = EFI_CACHEABLE | EFI_ALLOCATED;

  // Free heap
  MmramRanges[4].PhysicalStart = HobStart->EfiFreeMemoryBottom;
  MmramRanges[4].CpuStart      = HobStart->EfiFreeMemoryBottom;
  MmramRanges[4].PhysicalSize  = HobStart->EfiFreeMemoryTop - HobStart->EfiFreeMemoryBottom;
  MmramRanges[4].RegionState   = EFI_CACHEABLE;

  return EFI_SUCCESS;
}

/**
  Creates and initializes a new HOB list using boot information passed by privileged firmware.

  @param[in]  PayloadBootInfo      Boot information supplied by the platform.
  @param[out] CommunicationStatus  MM-private status storage for the lifetime of the core.

  @return The HOB list, or NULL if validation or allocation fails.
**/
VOID *
EFIAPI
CreateHobListFromBootInfo (
  IN  CONST RISCV_MM_BOOT_INFO  *PayloadBootInfo,
  OUT MM_COMM_BUFFER_STATUS     *CommunicationStatus
  )
{
  EFI_HOB_HANDOFF_INFO_TABLE      *HobStart;
  EFI_HOB_FIRMWARE_VOLUME         *FvHob;
  EFI_HOB_GENERIC_HEADER          *HobEnd;
  MM_COMM_BUFFER                  *MmCommBuffer;
  EFI_MMRAM_HOB_DESCRIPTOR_BLOCK  *MmramRangesHob;
  EFI_MMRAM_DESCRIPTOR            *MmramRanges;
  MP_INFORMATION_HOB_DATA         *MpInformationHobData;
  UINT64                          HeapTop;
  UINT64                          MinimumFreeSize;
  UINT32                          MpInfoBufferSize;
  UINT32                          MmramBufferSize;

  // The platform supplies a single inline CPU record and a 32-bit RPMI window size.
  if ((PayloadBootInfo == NULL) ||
      (CommunicationStatus == NULL) ||
      (PayloadBootInfo->NumCpus != 1) ||
      (PayloadBootInfo->NumMmMemRegions != 5) ||
      (PayloadBootInfo->MmMemBase >= PayloadBootInfo->MmMemLimit) ||
      (PayloadBootInfo->MmMemLimit > MAX_UINTN) ||
      (PayloadBootInfo->MmImageBase < PayloadBootInfo->MmMemBase) ||
      (PayloadBootInfo->MmImageBase >= PayloadBootInfo->MmMemLimit) ||
      (PayloadBootInfo->MmImageSize == 0) ||
      (PayloadBootInfo->MmImageSize > PayloadBootInfo->MmMemLimit - PayloadBootInfo->MmImageBase) ||
      (PayloadBootInfo->MmHeapBase == 0) ||
      ((PayloadBootInfo->MmHeapBase & EFI_PAGE_MASK) != 0) ||
      (PayloadBootInfo->MmHeapBase < PayloadBootInfo->MmMemBase) ||
      (PayloadBootInfo->MmHeapBase >= PayloadBootInfo->MmMemLimit) ||
      (PayloadBootInfo->MmHeapSize < EFI_PAGE_SIZE) ||
      ((PayloadBootInfo->MmHeapSize & EFI_PAGE_MASK) != 0) ||
      (PayloadBootInfo->MmHeapSize > PayloadBootInfo->MmMemLimit - PayloadBootInfo->MmHeapBase) ||
      (PayloadBootInfo->MmStackBase > PayloadBootInfo->MmMemLimit) ||
      (PayloadBootInfo->MmStackBase < PayloadBootInfo->MmMemBase) ||
      (PayloadBootInfo->MmPcpuStackSize == 0) ||
      (PayloadBootInfo->MmPcpuStackSize > PayloadBootInfo->MmStackBase - PayloadBootInfo->MmMemBase) ||
      (PayloadBootInfo->MmNsCommBufBase == 0) ||
      (PayloadBootInfo->MmNsCommBufSize == 0) ||
      (PayloadBootInfo->MmNsCommBufSize > MAX_UINT32) ||
      ((PayloadBootInfo->MmNsCommBufBase & EFI_PAGE_MASK) != 0) ||
      ((PayloadBootInfo->MmNsCommBufSize & EFI_PAGE_MASK) != 0) ||
      (PayloadBootInfo->MmNsCommBufBase > MAX_UINTN - PayloadBootInfo->MmNsCommBufSize) ||
      ((PayloadBootInfo->MmNsCommBufBase < PayloadBootInfo->MmMemLimit) &&
       (PayloadBootInfo->MmNsCommBufBase + PayloadBootInfo->MmNsCommBufSize > PayloadBootInfo->MmMemBase)))
  {
    return NULL;
  }

  // The heap must not cover the boot FV or the active downward-growing stack.
  HeapTop = PayloadBootInfo->MmHeapBase + PayloadBootInfo->MmHeapSize;
  if (((PayloadBootInfo->MmHeapBase < PayloadBootInfo->MmImageBase + PayloadBootInfo->MmImageSize) &&
       (HeapTop > PayloadBootInfo->MmImageBase)) ||
      ((PayloadBootInfo->MmHeapBase < PayloadBootInfo->MmStackBase) &&
       (HeapTop > PayloadBootInfo->MmStackBase - PayloadBootInfo->MmPcpuStackSize)))
  {
    return NULL;
  }

  // The first heap page always has room for the PHIT and boot FV HOB.
  HobStart = (EFI_HOB_HANDOFF_INFO_TABLE *)(UINTN)PayloadBootInfo->MmHeapBase;
  FvHob    = (EFI_HOB_FIRMWARE_VOLUME *)(HobStart + 1);
  ZeroMem (HobStart, sizeof (*HobStart) + sizeof (*FvHob));
  HobStart->Header.HobType   = EFI_HOB_TYPE_HANDOFF;
  HobStart->Header.HobLength = sizeof (*HobStart);
  HobStart->Version          = EFI_HOB_HANDOFF_TABLE_VERSION;
  HobStart->BootMode         = BOOT_WITH_FULL_CONFIGURATION;
  HobStart->EfiMemoryBottom  = PayloadBootInfo->MmMemBase;
  HobStart->EfiMemoryTop     = PayloadBootInfo->MmMemLimit;
  HobStart->EfiFreeMemoryTop = HeapTop;
  HobStart->EfiEndOfHobList  = (UINTN)(FvHob + 1);

  FvHob->Header.HobType   = EFI_HOB_TYPE_FV;
  FvHob->Header.HobLength = sizeof (*FvHob);
  FvHob->BaseAddress      = PayloadBootInfo->MmImageBase;
  FvHob->Length           = PayloadBootInfo->MmImageSize;

  // Create MP Information HOB
  MpInfoBufferSize = OFFSET_OF (MP_INFORMATION_HOB_DATA, ProcessorInfoBuffer) +
                     (sizeof (EFI_PROCESSOR_INFORMATION) * PayloadBootInfo->NumCpus);

  MpInformationHobData = AppendGuidHob (HobStart, &gMpInformationHobGuid, MpInfoBufferSize);
  if (MpInformationHobData == NULL) {
    return NULL;
  }

  PopulateMpInformation (MpInformationHobData, PayloadBootInfo);

  // Only the PI message is shared. The MM entry point owns the Core's status,
  // which is not part of the RPMI MM shared-memory layout.
  MmCommBuffer = AppendGuidHob (HobStart, &gMmCommBufferHobGuid, sizeof (*MmCommBuffer));
  if (MmCommBuffer == NULL) {
    return NULL;
  }

  ZeroMem (CommunicationStatus, sizeof (*CommunicationStatus));
  MmCommBuffer->PhysicalStart = PayloadBootInfo->MmNsCommBufBase;
  MmCommBuffer->NumberOfPages = EFI_SIZE_TO_PAGES (PayloadBootInfo->MmNsCommBufSize);
  MmCommBuffer->Status        = (EFI_PHYSICAL_ADDRESS)(UINTN)CommunicationStatus;

  // Create MMRAM ranges HOB
  MmramBufferSize = OFFSET_OF (EFI_MMRAM_HOB_DESCRIPTOR_BLOCK, Descriptor) +
                    (PayloadBootInfo->NumMmMemRegions * sizeof (EFI_MMRAM_DESCRIPTOR));

  MmramRangesHob = AppendGuidHob (HobStart, &gEfiMmPeiMmramMemoryReserveGuid, MmramBufferSize);
  if (MmramRangesHob == NULL) {
    return NULL;
  }

  // Include the end marker in the allocated range before describing free MMRAM.
  HobEnd                        = (EFI_HOB_GENERIC_HEADER *)(UINTN)HobStart->EfiEndOfHobList;
  HobEnd->HobType               = EFI_HOB_TYPE_END_OF_HOB_LIST;
  HobEnd->HobLength             = sizeof (*HobEnd);
  HobEnd->Reserved              = 0;
  HobStart->EfiFreeMemoryBottom = ALIGN_VALUE (
                                    (UINTN)(HobEnd + 1),
                                    EFI_PAGE_SIZE
                                    );

  // MM Core skips ranges below 1 MiB. Allow for its memory map, first pool
  // page and communication buffer copy before publishing the heap ranges.
  MinimumFreeSize = RUNTIME_PAGE_ALLOCATION_GRANULARITY + EFI_PAGE_SIZE +
                    PayloadBootInfo->MmNsCommBufSize;
  if ((HobStart->EfiFreeMemoryBottom <= PayloadBootInfo->MmHeapBase) ||
      (HobStart->EfiFreeMemoryBottom < BASE_1MB) ||
      (HobStart->EfiFreeMemoryBottom >= HeapTop) ||
      (HeapTop - HobStart->EfiFreeMemoryBottom < MinimumFreeSize))
  {
    return NULL;
  }

  MmramRangesHob->NumberOfMmReservedRegions = PayloadBootInfo->NumMmMemRegions;
  MmramRanges                               = &MmramRangesHob->Descriptor[0];
  if (PopulateMmramRanges (MmramRanges, PayloadBootInfo, HobStart) != EFI_SUCCESS) {
    return NULL;
  }

  return HobStart;
}
