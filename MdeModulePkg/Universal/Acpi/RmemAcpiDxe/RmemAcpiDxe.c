/** @file
  Publishes the Reserved-Memory Reporting (RMEM) ACPI table.

  Copyright (c) Microsoft Corporation.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <PiDxe.h>

#include <Pi/PiHob.h>

#include <Guid/EventGroup.h>
#include <Guid/ReservedMemoryReportingHob.h>
#include <Guid/ReservedMemoryReportingTable.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/HobLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PcdLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Protocol/AcpiTable.h>
#include <Protocol/ReservedMemoryReporting.h>

#define RMEM_MAX_ENTRIES  64

STATIC_ASSERT (RMEM_MAX_ENTRIES <= MAX_UINT16, "RMEM entry count does not fit in the table header");

static RMEM_ENTRY  mEntries[RMEM_MAX_ENTRIES];
static UINT16      mEntryCount;
static BOOLEAN     mFinalized;
static EFI_EVENT   mPublicationEvent;
static UINT64      mMaximumPhysicalAddress = MAX_UINT64;

/**
  Sets the maximum physical address from the CPU HOB.

  @retval EFI_SUCCESS           The address limit was initialized.
  @retval EFI_NOT_FOUND         The CPU HOB is missing.
  @retval EFI_COMPROMISED_DATA  The CPU address width is invalid.
**/
static
EFI_STATUS
RmemInitializeMaximumPhysicalAddress (
  VOID
  )
{
  EFI_HOB_CPU  *CpuHob;
  UINT8        PhysicalAddressBits;

  CpuHob = (EFI_HOB_CPU *)GetFirstHob (EFI_HOB_TYPE_CPU);
  if (CpuHob == NULL) {
    DEBUG ((DEBUG_ERROR, "RMEM: CPU HOB not found\n"));
    return EFI_NOT_FOUND;
  }

  PhysicalAddressBits = CpuHob->SizeOfMemorySpace;
  if ((PhysicalAddressBits == 0) || (PhysicalAddressBits > 64)) {
    DEBUG ((DEBUG_ERROR, "RMEM: CPU HOB contains invalid physical-address width %u\n", PhysicalAddressBits));
    ASSERT ((PhysicalAddressBits > 0) && (PhysicalAddressBits <= 64));
    return EFI_COMPROMISED_DATA;
  }

  if (PhysicalAddressBits < 64) {
    mMaximumPhysicalAddress = LShiftU64 (1, PhysicalAddressBits) - 1;
  } else {
    mMaximumPhysicalAddress = MAX_UINT64;
  }

  return EFI_SUCCESS;
}

/**
  Checks that a range is page-aligned, nonempty, and contained within the
  platform physical address space.

  @param[in] Base  The physical start address.
  @param[in] Size  The range size in bytes.

  @retval TRUE   The range is valid.
  @retval FALSE  The range is invalid.
**/
static
BOOLEAN
RmemRangeIsValid (
  IN EFI_PHYSICAL_ADDRESS  Base,
  IN UINT64                Size
  )
{
  if ((Size == 0) ||
      ((Base & EFI_PAGE_MASK) != 0) ||
      ((Size & EFI_PAGE_MASK) != 0) ||
      ((Size - 1) > mMaximumPhysicalAddress))
  {
    return FALSE;
  }

  return Base <= (mMaximumPhysicalAddress - (Size - 1));
}

/**
  Checks whether two valid ranges share at least one byte. Ranges that only
  touch at adjacent endpoints do not overlap.

  Both ranges must first pass RmemRangeIsValid() so the inclusive end-address
  calculations cannot overflow.

  @param[in] FirstBase   The first range's physical start address.
  @param[in] FirstSize   The first range's size in bytes.
  @param[in] SecondBase  The second range's physical start address.
  @param[in] SecondSize  The second range's size in bytes.

  @retval TRUE   The ranges overlap.
  @retval FALSE  The ranges do not overlap.
**/
static
BOOLEAN
RmemRangesOverlap (
  IN EFI_PHYSICAL_ADDRESS  FirstBase,
  IN UINT64                FirstSize,
  IN EFI_PHYSICAL_ADDRESS  SecondBase,
  IN UINT64                SecondSize
  )
{
  return (FirstBase <= (SecondBase + SecondSize - 1)) &&
         (SecondBase <= (FirstBase + FirstSize - 1));
}

/**
  Validates and records a reservation before table finalization.

  @param[in] This      The registration protocol instance.
  @param[in] Base      The actual physical start address.
  @param[in] Size      The reservation size in bytes.
  @param[in] Category  The reservation's purpose category.
  @param[in] Flags     The reservation attributes.
  @param[in] Label     A nonempty diagnostic label copied on registration.

  @retval EFI_SUCCESS           The reservation was recorded.
  @retval EFI_INVALID_PARAMETER A parameter is invalid.
  @retval EFI_ACCESS_DENIED     Registration is closed or the range overlaps.
  @retval EFI_BAD_BUFFER_SIZE   The label is too long.
  @retval EFI_OUT_OF_RESOURCES  The registration capacity was reached.
**/
static
EFI_STATUS
EFIAPI
RmemAddReservedRange (
  IN EDKII_RMEM_REGISTRATION_PROTOCOL  *This,
  IN EFI_PHYSICAL_ADDRESS              Base,
  IN UINT64                            Size,
  IN RMEM_CATEGORY                     Category,
  IN UINT16                            Flags,
  IN CONST CHAR8                       *Label
  )
{
  UINTN       LabelLength;
  UINT32      Index;
  EFI_STATUS  Status;
  EFI_TPL     OldTpl;

  if (This == NULL) {
    DEBUG ((DEBUG_ERROR, "RMEM: Registration protocol pointer is NULL\n"));
    return EFI_INVALID_PARAMETER;
  }

  if (This->Revision != EDKII_RMEM_REGISTRATION_PROTOCOL_REVISION) {
    DEBUG ((
      DEBUG_ERROR,
      "RMEM: Unsupported registration protocol revision %u\n",
      This->Revision
      ));
    return EFI_INVALID_PARAMETER;
  }

  OldTpl = gBS->RaiseTPL (TPL_NOTIFY);

  if (mFinalized) {
    DEBUG ((DEBUG_WARN, "RMEM: Registration attempted after table finalization\n"));
    Status = EFI_ACCESS_DENIED;
    goto Exit;
  }

  if ((Flags & ~RMEM_ENTRY_FLAG_VALID_MASK) != 0) {
    DEBUG ((DEBUG_ERROR, "RMEM: Unsupported flags 0x%04x\n", Flags));
    Status = EFI_INVALID_PARAMETER;
    goto Exit;
  }

  if (!RmemRangeIsValid (Base, Size)) {
    if ((Flags & RMEM_ENTRY_FLAG_ADDRESS_HIDDEN) != 0) {
      DEBUG ((
        DEBUG_ERROR,
        "RMEM: Invalid hidden range size=0x%lx maximum=0x%lx\n",
        Size,
        mMaximumPhysicalAddress
        ));
    } else {
      DEBUG ((
        DEBUG_ERROR,
        "RMEM: Invalid range base=0x%lx size=0x%lx maximum=0x%lx\n",
        Base,
        Size,
        mMaximumPhysicalAddress
        ));
    }

    Status = EFI_INVALID_PARAMETER;
    goto Exit;
  }

  if ((Category == RmemCategoryUnknown) ||
      ((UINT32)Category >= (UINT32)RmemCategoryMax))
  {
    DEBUG ((DEBUG_ERROR, "RMEM: Invalid category %u\n", (UINT32)Category));
    Status = EFI_INVALID_PARAMETER;
    goto Exit;
  }

  if ((Label == NULL) || (Label[0] == '\0')) {
    DEBUG ((DEBUG_ERROR, "RMEM: A nonempty diagnostic label is required\n"));
    Status = EFI_INVALID_PARAMETER;
    goto Exit;
  }

  LabelLength = AsciiStrnLenS (Label, RMEM_LABEL_MAX_LEN);
  if (LabelLength >= RMEM_LABEL_MAX_LEN) {
    DEBUG ((DEBUG_ERROR, "RMEM: Label exceeds %u bytes including its terminator\n", RMEM_LABEL_MAX_LEN));
    Status = EFI_BAD_BUFFER_SIZE;
    goto Exit;
  }

  for (Index = 0; Index < LabelLength; Index++) {
    if (((UINT8)Label[Index] < ' ') ||
        ((UINT8)Label[Index] > '~'))
    {
      DEBUG ((DEBUG_ERROR, "RMEM: Label contains a non-printable ASCII character\n"));
      Status = EFI_INVALID_PARAMETER;
      goto Exit;
    }
  }

  for (Index = 0; Index < mEntryCount; Index++) {
    if (RmemRangesOverlap (
          mEntries[Index].Base,
          mEntries[Index].Size,
          Base,
          Size
          ))
    {
      if ((Flags & RMEM_ENTRY_FLAG_ADDRESS_HIDDEN) != 0) {
        DEBUG ((
          DEBUG_ERROR,
          "RMEM: Hidden range size=0x%lx overlaps entry %u\n",
          Size,
          Index
          ));
      } else {
        DEBUG ((
          DEBUG_ERROR,
          "RMEM: Range base=0x%lx size=0x%lx overlaps entry %u\n",
          Base,
          Size,
          Index
          ));
      }

      Status = EFI_ACCESS_DENIED;
      goto Exit;
    }
  }

  if (mEntryCount >= RMEM_MAX_ENTRIES) {
    DEBUG ((DEBUG_ERROR, "RMEM: Registration capacity of %u entries has been reached\n", RMEM_MAX_ENTRIES));
    Status = EFI_OUT_OF_RESOURCES;
    goto Exit;
  }

  ZeroMem (&mEntries[mEntryCount], sizeof (mEntries[mEntryCount]));
  mEntries[mEntryCount].Base     = Base;
  mEntries[mEntryCount].Size     = Size;
  mEntries[mEntryCount].Category = (UINT16)Category;
  mEntries[mEntryCount].Flags    = Flags;
  CopyMem (
    mEntries[mEntryCount].Label,
    Label,
    LabelLength + 1
    );
  mEntryCount++;

  Status = EFI_SUCCESS;

Exit:
  gBS->RestoreTPL (OldTpl);
  return Status;
}

static EDKII_RMEM_REGISTRATION_PROTOCOL  mRmemProtocol = {
  EDKII_RMEM_REGISTRATION_PROTOCOL_REVISION,
  RmemAddReservedRange
};

/**
  Imports valid RMEM GUID HOB records and rejects invalid records.

  @retval EFI_SUCCESS  All available records were processed.
**/
static
EFI_STATUS
RmemImportHobs (
  VOID
  )
{
  EFI_HOB_GUID_TYPE  *GuidHob;
  EFI_HOB_GUID_TYPE  *NextGuidHob;
  RMEM_HOB_RECORD    *Record;
  EFI_STATUS         Status;
  UINT32             HobIndex;

  HobIndex = 0;
  GuidHob  = GetFirstGuidHob (&gEdkiiRmemRecordHobGuid);
  while (GuidHob != NULL) {
    NextGuidHob = GetNextGuidHob (
                    &gEdkiiRmemRecordHobGuid,
                    GET_NEXT_HOB (GuidHob)
                    );

    if (GET_GUID_HOB_DATA_SIZE (GuidHob) != sizeof (RMEM_HOB_RECORD)) {
      DEBUG ((
        DEBUG_ERROR,
        "RMEM: HOB %u has invalid payload size %u\n",
        HobIndex,
        (UINT32)GET_GUID_HOB_DATA_SIZE (GuidHob)
        ));
      ASSERT (GET_GUID_HOB_DATA_SIZE (GuidHob) == sizeof (RMEM_HOB_RECORD));
      GuidHob = NextGuidHob;
      HobIndex++;
      continue;
    }

    Record = (RMEM_HOB_RECORD *)GET_GUID_HOB_DATA (GuidHob);
    Status = RmemAddReservedRange (
               &mRmemProtocol,
               Record->Base,
               Record->Size,
               (RMEM_CATEGORY)Record->Category,
               Record->Flags,
               Record->Label
               );
    if (EFI_ERROR (Status)) {
      DEBUG ((DEBUG_ERROR, "RMEM: HOB %u was rejected: %r\n", HobIndex, Status));
      ASSERT_EFI_ERROR (Status);
    }

    GuidHob = NextGuidHob;
    HobIndex++;
  }

  return EFI_SUCCESS;
}

/**
  Serializes accepted reservations and installs the RMEM ACPI table.

  @retval EFI_SUCCESS           The table was installed.
  @retval EFI_NOT_FOUND         No reservations or ACPI table protocol exist.
  @retval EFI_OUT_OF_RESOURCES  The table buffer could not be allocated.
  @return Other errors returned by the ACPI table protocol.
**/
static
EFI_STATUS
RmemPublishTable (
  VOID
  )
{
  EFI_ACPI_TABLE_PROTOCOL  *AcpiTableProtocol;
  RMEM_TABLE_HEADER        *Table;
  RMEM_ENTRY               *TableEntries;
  EFI_STATUS               Status;
  UINT32                   Index;
  UINTN                    TableKey;
  UINTN                    TableSize;

  if (mEntryCount == 0) {
    return EFI_NOT_FOUND;
  }

  TableSize = sizeof (RMEM_TABLE_HEADER) +
              ((UINTN)mEntryCount * sizeof (RMEM_ENTRY));
  Table = AllocateZeroPool (TableSize);
  if (Table == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  Table->Header.Signature = RMEM_TABLE_SIGNATURE;
  Table->Header.Length    = (UINT32)TableSize;
  Table->Header.Revision  = RMEM_TABLE_REVISION;
  CopyMem (
    Table->Header.OemId,
    PcdGetPtr (PcdAcpiDefaultOemId),
    MIN (PcdGetSize (PcdAcpiDefaultOemId), sizeof (Table->Header.OemId))
    );
  WriteUnaligned64 (
    &Table->Header.OemTableId,
    PcdGet64 (PcdAcpiDefaultOemTableId)
    );
  Table->Header.OemRevision     = PcdGet32 (PcdAcpiDefaultOemRevision);
  Table->Header.CreatorId       = PcdGet32 (PcdAcpiDefaultCreatorId);
  Table->Header.CreatorRevision = PcdGet32 (PcdAcpiDefaultCreatorRevision);
  Table->EntryCount             = mEntryCount;
  Table->EntryOffset            = (UINT16)sizeof (RMEM_TABLE_HEADER);

  CopyMem (
    (UINT8 *)Table + Table->EntryOffset,
    mEntries,
    (UINTN)mEntryCount * sizeof (RMEM_ENTRY)
    );
  TableEntries = (RMEM_ENTRY *)((UINT8 *)Table + Table->EntryOffset);
  for (Index = 0; Index < mEntryCount; Index++) {
    if ((TableEntries[Index].Flags & RMEM_ENTRY_FLAG_ADDRESS_HIDDEN) != 0) {
      TableEntries[Index].Base = 0;
    }
  }

  Table->Header.Checksum = CalculateCheckSum8 ((UINT8 *)Table, TableSize);

  Status = gBS->LocateProtocol (
                  &gEfiAcpiTableProtocolGuid,
                  NULL,
                  (VOID **)&AcpiTableProtocol
                  );
  if (!EFI_ERROR (Status)) {
    Status = AcpiTableProtocol->InstallAcpiTable (
                                  AcpiTableProtocol,
                                  Table,
                                  TableSize,
                                  &TableKey
                                  );
  }

  FreePool (Table);
  return Status;
}

/**
  Freezes registration and publishes the table at ReadyToBoot.

  @param[in] Event    The publication event to close.
  @param[in] Context  Unused notification context.
**/
static
VOID
EFIAPI
RmemOnPublicationEvent (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  EFI_STATUS  Status;
  EFI_TPL     OldTpl;

  (VOID)Context;

  OldTpl     = gBS->RaiseTPL (TPL_NOTIFY);
  mFinalized = TRUE;
  gBS->RestoreTPL (OldTpl);

  Status = RmemPublishTable ();
  if ((Status != EFI_NOT_FOUND) && EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "RMEM: Failed to publish table: %r\n", Status));
  }

  gBS->CloseEvent (Event);
  mPublicationEvent = NULL;
}

/**
  Installs the registration protocol and creates its publication event.

  @retval EFI_SUCCESS  The protocol and event were installed.
  @return An error from protocol installation or event creation.
**/
static
EFI_STATUS
RmemInstallProtocolAndEvent (
  VOID
  )
{
  EFI_HANDLE  ProtocolHandle;
  EFI_STATUS  Status;

  ProtocolHandle = NULL;
  Status         = gBS->InstallProtocolInterface (
                          &ProtocolHandle,
                          &gEdkiiRmemRegistrationProtocolGuid,
                          EFI_NATIVE_INTERFACE,
                          &mRmemProtocol
                          );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = gBS->CreateEventEx (
                  EVT_NOTIFY_SIGNAL,
                  TPL_CALLBACK,
                  RmemOnPublicationEvent,
                  NULL,
                  &gEfiEventReadyToBootGuid,
                  &mPublicationEvent
                  );
  if (EFI_ERROR (Status)) {
    gBS->UninstallProtocolInterface (
           ProtocolHandle,
           &gEdkiiRmemRegistrationProtocolGuid,
           &mRmemProtocol
           );
  }

  return Status;
}

/**
  Initializes the RMEM publisher and opens reservation registration.

  @param[in] ImageHandle  The firmware image handle, unused by this driver.
  @param[in] SystemTable  The firmware system table, unused by this driver.

  @retval EFI_SUCCESS  The publisher was initialized.
  @return An initialization or protocol/event installation error.
**/
EFI_STATUS
EFIAPI
RmemAcpiDxeEntryPoint (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;

  // Required by the UEFI driver entry-point ABI but unused by this driver.
  (VOID)ImageHandle;
  (VOID)SystemTable;

  Status = RmemInitializeMaximumPhysicalAddress ();
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = RmemImportHobs ();
  if (EFI_ERROR (Status)) {
    return Status;
  }

  return RmemInstallProtocolAndEvent ();
}
