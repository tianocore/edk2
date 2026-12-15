/** @file
  Host-based unit tests for the RMEM ACPI publisher.

  Copyright (c) Microsoft Corporation.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Uefi.h>

#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/UnitTestLib.h>

#include "../RmemAcpiDxe.c"

#define UNIT_TEST_APP_NAME     "RMEM ACPI DXE Unit Tests"
#define UNIT_TEST_APP_VERSION  "1.0"

EFI_BOOT_SERVICES               MockBoot;
EFI_BOOT_SERVICES               *gBS = &MockBoot;
static EFI_ACPI_TABLE_PROTOCOL  mMockAcpiTableProtocol;
static EFI_STATUS               mLocateProtocolStatus;
static EFI_STATUS               mInstallAcpiTableStatus;
static EFI_STATUS               mInstallProtocolStatus;
static EFI_STATUS               mCreateEventStatus;
static UINTN                    mCloseEventCalls;
static UINTN                    mUninstallProtocolCalls;
static UINTN                    mInstalledTableSize;
static UINT8                    mInstalledTable[sizeof (RMEM_TABLE_HEADER) + sizeof (RMEM_ENTRY)];
static EFI_TPL                  mCurrentTpl;
static EFI_TPL                  mLastRaisedTpl;
static EFI_TPL                  mInstallAcpiTableTpl;
static UINTN                    mRaiseTplCalls;
static UINTN                    mRestoreTplCalls;
static BOOLEAN                  mPublicationPending;

/**
  Raises the simulated task priority.

  @param[in] NewTpl  The priority to enter.
  @return The previous task priority.
**/
static
EFI_TPL
EFIAPI
MockRaiseTpl (
  IN EFI_TPL  NewTpl
  )
{
  EFI_TPL  OldTpl;

  ASSERT (NewTpl >= mCurrentTpl);
  OldTpl         = mCurrentTpl;
  mCurrentTpl    = NewTpl;
  mLastRaisedTpl = NewTpl;
  mRaiseTplCalls++;
  return OldTpl;
}

/**
  Restores task priority and delivers a pending publication callback.

  @param[in] OldTpl  The task priority to restore.
**/
static
VOID
EFIAPI
MockRestoreTpl (
  IN EFI_TPL  OldTpl
  )
{
  ASSERT (OldTpl <= mCurrentTpl);
  mCurrentTpl = OldTpl;
  mRestoreTplCalls++;
  if (mPublicationPending && (OldTpl < TPL_CALLBACK)) {
    mPublicationPending = FALSE;
    mCurrentTpl         = TPL_CALLBACK;
    RmemOnPublicationEvent ((EFI_EVENT)(UINTN)3, NULL);
    mCurrentTpl = OldTpl;
  }
}

/**
  Reports that this test environment has no HOBs of the requested type.

  @param[in] Type  The requested HOB type.
  @return NULL because no HOB is available.
**/
VOID *
EFIAPI
GetFirstHob (
  IN UINT16  Type
  )
{
  return NULL;
}

/**
  Reports that this test environment has no GUID HOBs.

  @param[in] Guid  The requested HOB GUID.
  @return NULL because no GUID HOB is available.
**/
VOID *
EFIAPI
GetFirstGuidHob (
  IN CONST EFI_GUID  *Guid
  )
{
  return NULL;
}

/**
  Reports that no further GUID HOBs are available.

  @param[in] Guid      The requested HOB GUID.
  @param[in] HobStart  The starting HOB address.
  @return NULL because no GUID HOB is available.
**/
VOID *
EFIAPI
GetNextGuidHob (
  IN CONST EFI_GUID  *Guid,
  IN CONST VOID      *HobStart
  )
{
  return NULL;
}

/**
  Captures a published ACPI table or returns the configured failure.

  @param[in] This                 The mock ACPI table protocol.
  @param[in] AcpiTableBuffer      The serialized table to capture.
  @param[in] AcpiTableBufferSize  The serialized table size.
  @param[out] TableKey            Receives the mock installation key.
  @return The configured status or EFI_BAD_BUFFER_SIZE for an oversized table.
**/
static
EFI_STATUS
EFIAPI
MockInstallAcpiTable (
  IN  EFI_ACPI_TABLE_PROTOCOL  *This,
  IN  VOID                     *AcpiTableBuffer,
  IN  UINTN                    AcpiTableBufferSize,
  OUT UINTN                    *TableKey
  )
{
  mInstallAcpiTableTpl = mCurrentTpl;
  if (EFI_ERROR (mInstallAcpiTableStatus)) {
    return mInstallAcpiTableStatus;
  }

  if (AcpiTableBufferSize > sizeof (mInstalledTable)) {
    return EFI_BAD_BUFFER_SIZE;
  }

  CopyMem (mInstalledTable, AcpiTableBuffer, AcpiTableBufferSize);
  mInstalledTableSize = AcpiTableBufferSize;
  *TableKey           = 1;
  return EFI_SUCCESS;
}

/**
  Returns the mock ACPI table protocol or the configured failure.

  @param[in] Protocol      The requested protocol GUID.
  @param[in] Registration  Optional protocol notification registration.
  @param[out] Interface   Receives the mock protocol interface.
  @return The configured protocol lookup status.
**/
static
EFI_STATUS
EFIAPI
MockLocateProtocol (
  IN  EFI_GUID  *Protocol,
  IN  VOID      *Registration OPTIONAL,
  OUT VOID      **Interface
  )
{
  if (!EFI_ERROR (mLocateProtocolStatus)) {
    *Interface = &mMockAcpiTableProtocol;
  }

  return mLocateProtocolStatus;
}

/**
  Simulates registration protocol installation.

  @param[in,out] Handle    Receives the mock protocol handle on success.
  @param[in] Protocol      The protocol GUID.
  @param[in] InterfaceType The protocol interface type.
  @param[in] Interface     The protocol interface.
  @return The configured installation status.
**/
static
EFI_STATUS
EFIAPI
MockInstallProtocolInterface (
  IN OUT EFI_HANDLE          *Handle,
  IN     EFI_GUID            *Protocol,
  IN     EFI_INTERFACE_TYPE  InterfaceType,
  IN     VOID                *Interface
  )
{
  if (!EFI_ERROR (mInstallProtocolStatus)) {
    *Handle = (EFI_HANDLE)(UINTN)1;
  }

  return mInstallProtocolStatus;
}

/**
  Records removal of the mock registration protocol.

  @param[in] Handle     The protocol handle.
  @param[in] Protocol   The protocol GUID.
  @param[in] Interface  The protocol interface.
  @retval EFI_SUCCESS  The removal was recorded.
**/
static
EFI_STATUS
EFIAPI
MockUninstallProtocolInterface (
  IN EFI_HANDLE  Handle,
  IN EFI_GUID    *Protocol,
  IN VOID        *Interface
  )
{
  mUninstallProtocolCalls++;
  return EFI_SUCCESS;
}

/**
  Simulates creation of the RMEM publication event.

  @param[in] Type             The event type.
  @param[in] NotifyTpl        The notification task priority.
  @param[in] NotifyFunction   The notification callback.
  @param[in] NotifyContext    The notification context.
  @param[in] EventGroup       The notification event group.
  @param[out] Event           Receives the mock event handle on success.
  @return The configured event creation status.
**/
static
EFI_STATUS
EFIAPI
MockCreateEventEx (
  IN       UINT32            Type,
  IN       EFI_TPL           NotifyTpl,
  IN       EFI_EVENT_NOTIFY  NotifyFunction OPTIONAL,
  IN CONST VOID              *NotifyContext OPTIONAL,
  IN CONST EFI_GUID          *EventGroup OPTIONAL,
  OUT      EFI_EVENT         *Event
  )
{
  if (!EFI_ERROR (mCreateEventStatus)) {
    *Event = (EFI_EVENT)(UINTN)2;
  }

  return mCreateEventStatus;
}

/**
  Records closure of the mock publication event.

  @param[in] Event  The event handle to close.
  @retval EFI_SUCCESS  The closure was recorded.
**/
static
EFI_STATUS
EFIAPI
MockCloseEvent (
  IN EFI_EVENT  Event
  )
{
  mCloseEventCalls++;
  return EFI_SUCCESS;
}

/**
  Resets publisher state and mock boot services before each test.

  @param[in] Context  Unused test context.
  @retval UNIT_TEST_PASSED  Test state was reset.
**/
static
UNIT_TEST_STATUS
EFIAPI
ResetRmemState (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  ZeroMem (mEntries, sizeof (mEntries));
  mEntryCount             = 0;
  mFinalized              = FALSE;
  mPublicationEvent       = NULL;
  mMaximumPhysicalAddress = MAX_UINT64;

  ZeroMem (&MockBoot, sizeof (MockBoot));
  MockBoot.LocateProtocol             = MockLocateProtocol;
  MockBoot.InstallProtocolInterface   = MockInstallProtocolInterface;
  MockBoot.UninstallProtocolInterface = MockUninstallProtocolInterface;
  MockBoot.CreateEventEx              = MockCreateEventEx;
  MockBoot.CloseEvent                 = MockCloseEvent;
  MockBoot.RaiseTPL                   = MockRaiseTpl;
  MockBoot.RestoreTPL                 = MockRestoreTpl;

  mMockAcpiTableProtocol.InstallAcpiTable = MockInstallAcpiTable;
  mLocateProtocolStatus                   = EFI_SUCCESS;
  mInstallAcpiTableStatus                 = EFI_SUCCESS;
  mInstallProtocolStatus                  = EFI_SUCCESS;
  mCreateEventStatus                      = EFI_SUCCESS;
  mCloseEventCalls                        = 0;
  mUninstallProtocolCalls                 = 0;
  mInstalledTableSize                     = 0;
  mCurrentTpl                             = TPL_APPLICATION;
  mLastRaisedTpl                          = TPL_APPLICATION;
  mInstallAcpiTableTpl                    = TPL_HIGH_LEVEL;
  mRaiseTplCalls                          = 0;
  mRestoreTplCalls                        = 0;
  mPublicationPending                     = FALSE;
  ZeroMem (mInstalledTable, sizeof (mInstalledTable));
  return UNIT_TEST_PASSED;
}

/**
  Tests registration of valid reservations and copying of labels.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
ValidRangesAreRegistered (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS  Status;

  Status = RmemAddReservedRange (
             &mRmemProtocol,
             0x1000,
             0x1000,
             RmemCategorySecurity,
             0,
             "Secure"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_SUCCESS);
  UT_ASSERT_EQUAL (mEntryCount, 1);
  UT_ASSERT_EQUAL (mEntries[0].Base, 0x1000);
  UT_ASSERT_EQUAL (mEntries[0].Size, 0x1000);
  UT_ASSERT_EQUAL (mEntries[0].Category, RmemCategorySecurity);
  UT_ASSERT_EQUAL (AsciiStrCmp (mEntries[0].Label, "Secure"), 0);
  UT_ASSERT_TRUE (
    IsZeroBuffer (
      &mEntries[0].Label[sizeof ("Secure")],
      sizeof (mEntries[0].Label) - sizeof ("Secure")
      )
    );

  Status = RmemAddReservedRange (
             &mRmemProtocol,
             0x2000,
             0x1000,
             RmemCategoryFirmwareRuntime,
             0,
             "Reserved"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_SUCCESS);
  UT_ASSERT_EQUAL (mEntryCount, 2);
  UT_ASSERT_EQUAL (AsciiStrCmp (mEntries[1].Label, "Reserved"), 0);

  Status = RmemAddReservedRange (
             &mRmemProtocol,
             0x3000,
             0x1000,
             RmemCategoryOther,
             0,
             "R"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_SUCCESS);
  UT_ASSERT_EQUAL (mEntryCount, 3);
  UT_ASSERT_EQUAL (AsciiStrCmp (mEntries[2].Label, "R"), 0);
  UT_ASSERT_TRUE (
    IsZeroBuffer (
      &mEntries[2].Label[sizeof ("R")],
      sizeof (mEntries[2].Label) - sizeof ("R")
      )
    );

  return UNIT_TEST_PASSED;
}

/**
  Tests registration at each supported caller priority.

  @param[in] Context  The test context passed to the state reset.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
RegistrationRestoresCallerTpl (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_TPL     CallerTpl[3];
  EFI_STATUS  Status;
  UINTN       Index;

  CallerTpl[0] = TPL_APPLICATION;
  CallerTpl[1] = TPL_CALLBACK;
  CallerTpl[2] = TPL_NOTIFY;
  for (Index = 0; Index < ARRAY_SIZE (CallerTpl); Index++) {
    ResetRmemState (Context);
    mCurrentTpl = CallerTpl[Index];
    Status      = RmemAddReservedRange (
                    &mRmemProtocol,
                    0x1000,
                    0x1000,
                    RmemCategoryOther,
                    0,
                    "Reserved"
                    );
    UT_ASSERT_STATUS_EQUAL (Status, EFI_SUCCESS);
    UT_ASSERT_EQUAL (mEntryCount, 1);
    UT_ASSERT_EQUAL (mLastRaisedTpl, TPL_NOTIFY);
    UT_ASSERT_EQUAL (mCurrentTpl, CallerTpl[Index]);
    UT_ASSERT_EQUAL (mRaiseTplCalls, 1);
    UT_ASSERT_EQUAL (mRestoreTplCalls, 1);
  }

  return UNIT_TEST_PASSED;
}

/**
  Tests rejection of duplicate reservations.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
DuplicateRangesAreRejected (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS  Status;

  Status = RmemAddReservedRange (
             &mRmemProtocol,
             0x1000,
             0x1000,
             RmemCategorySecurity,
             0,
             "Secure"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_SUCCESS);

  Status = RmemAddReservedRange (
             &mRmemProtocol,
             0x1000,
             0x1000,
             RmemCategorySecurity,
             0,
             "Secure"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_ACCESS_DENIED);
  UT_ASSERT_EQUAL (mEntryCount, 1);
  UT_ASSERT_EQUAL (mCurrentTpl, TPL_APPLICATION);
  UT_ASSERT_EQUAL (mRaiseTplCalls, mRestoreTplCalls);

  return UNIT_TEST_PASSED;
}

/**
  Tests rejection of overlapping reservations while allowing adjacency.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
OverlappingRangesAreRejected (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS  Status;

  Status = RmemAddReservedRange (
             &mRmemProtocol,
             0x1000,
             0x2000,
             RmemCategorySecurity,
             0,
             "Secure"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_SUCCESS);

  Status = RmemAddReservedRange (
             &mRmemProtocol,
             0x2000,
             0x1000,
             RmemCategoryOther,
             0,
             "Overlap"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_ACCESS_DENIED);
  UT_ASSERT_EQUAL (mEntryCount, 1);

  return UNIT_TEST_PASSED;
}

/**
  Tests invalid protocol pointers, revisions, flags, and finalized state.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
InvalidParametersAreRejected (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EDKII_RMEM_REGISTRATION_PROTOCOL  InvalidProtocol;
  EFI_STATUS                        Status;

  Status = RmemAddReservedRange (
             NULL,
             0x1000,
             0x1000,
             RmemCategorySecurity,
             0,
             "Reserved"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_INVALID_PARAMETER);

  InvalidProtocol = mRmemProtocol;
  InvalidProtocol.Revision++;
  Status = RmemAddReservedRange (
             &InvalidProtocol,
             0x1000,
             0x1000,
             RmemCategorySecurity,
             0,
             "Reserved"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_INVALID_PARAMETER);

  Status = RmemAddReservedRange (
             &mRmemProtocol,
             0x1000,
             0,
             RmemCategorySecurity,
             0,
             "Reserved"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_INVALID_PARAMETER);

  return UNIT_TEST_PASSED;
}

/**
  Tests range alignment, address limits, overflow, and category validation.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
InvalidRangesAndCategoriesAreRejected (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS  Status;

  Status = RmemAddReservedRange (
             &mRmemProtocol,
             0xFFFFFFFFFFFFF000,
             0x2000,
             RmemCategorySecurity,
             0,
             "Reserved"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_INVALID_PARAMETER);

  Status = RmemAddReservedRange (
             &mRmemProtocol,
             0x1001,
             0x1000,
             RmemCategorySecurity,
             0,
             "Reserved"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_INVALID_PARAMETER);

  Status = RmemAddReservedRange (
             &mRmemProtocol,
             0x1000,
             0x1001,
             RmemCategorySecurity,
             0,
             "Reserved"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_INVALID_PARAMETER);

  mMaximumPhysicalAddress = 0x3FFF;
  Status                  = RmemAddReservedRange (
                              &mRmemProtocol,
                              0x3000,
                              0x2000,
                              RmemCategorySecurity,
                              0,
                              "Reserved"
                              );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_INVALID_PARAMETER);

  Status = RmemAddReservedRange (
             &mRmemProtocol,
             0x1000,
             0x1000,
             RmemCategoryUnknown,
             0,
             "Reserved"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_INVALID_PARAMETER);

  Status = RmemAddReservedRange (
             &mRmemProtocol,
             0x1000,
             0x1000,
             RmemCategoryMax,
             0,
             "Reserved"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_INVALID_PARAMETER);

  Status = RmemAddReservedRange (
             &mRmemProtocol,
             0x1000,
             0x1000,
             RmemCategoryOther,
             BIT15,
             "Reserved"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_INVALID_PARAMETER);
  UT_ASSERT_EQUAL (mCurrentTpl, TPL_APPLICATION);
  UT_ASSERT_EQUAL (mRaiseTplCalls, mRestoreTplCalls);

  return UNIT_TEST_PASSED;
}

/**
  Tests acceptance of a label at the supported length boundary.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
MaximumLengthLabelsAreAccepted (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  CHAR8       Label[RMEM_LABEL_MAX_LEN];
  EFI_STATUS  Status;

  SetMem (Label, RMEM_LABEL_MAX_LEN - 1, 'A');
  Label[0]                      = ' ';
  Label[RMEM_LABEL_MAX_LEN - 2] = '~';
  Label[RMEM_LABEL_MAX_LEN - 1] = '\0';
  Status                        = RmemAddReservedRange (
                                    &mRmemProtocol,
                                    0x1000,
                                    0x1000,
                                    RmemCategoryOther,
                                    0,
                                    Label
                                    );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_SUCCESS);
  UT_ASSERT_EQUAL (AsciiStrCmp (mEntries[0].Label, Label), 0);

  return UNIT_TEST_PASSED;
}

/**
  Tests rejection of an unterminated label at the size limit.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
OversizedLabelsAreRejected (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  CHAR8       Label[RMEM_LABEL_MAX_LEN + 1];
  EFI_STATUS  Status;

  SetMem (Label, RMEM_LABEL_MAX_LEN, 'A');
  Label[RMEM_LABEL_MAX_LEN] = '\0';
  Status                    = RmemAddReservedRange (
                                &mRmemProtocol,
                                0x1000,
                                0x1000,
                                RmemCategoryOther,
                                0,
                                Label
                                );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_BAD_BUFFER_SIZE);
  UT_ASSERT_EQUAL (mEntryCount, 0);
  UT_ASSERT_EQUAL (mCurrentTpl, TPL_APPLICATION);
  UT_ASSERT_EQUAL (mRaiseTplCalls, mRestoreTplCalls);

  return UNIT_TEST_PASSED;
}

/**
  Tests rejection of missing labels without changing reservation state.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
MissingLabelsAreRejected (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  CONST CHAR8  *Labels[2];
  EFI_STATUS   Status;
  UINTN        Index;

  Labels[0] = NULL;
  Labels[1] = "";
  for (Index = 0; Index < ARRAY_SIZE (Labels); Index++) {
    Status = RmemAddReservedRange (
               &mRmemProtocol,
               0x1000,
               0x1000,
               RmemCategoryOther,
               0,
               Labels[Index]
               );
    UT_ASSERT_STATUS_EQUAL (Status, EFI_INVALID_PARAMETER);
    UT_ASSERT_EQUAL (mEntryCount, 0);
    UT_ASSERT_TRUE (IsZeroBuffer (mEntries, sizeof (mEntries)));
    UT_ASSERT_EQUAL (mCurrentTpl, TPL_APPLICATION);
    UT_ASSERT_EQUAL (mRaiseTplCalls, mRestoreTplCalls);
  }

  return UNIT_TEST_PASSED;
}

/**
  Tests rejection of control and non-ASCII label characters.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
InvalidLabelCharactersAreRejected (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  UINT8       InvalidCharacters[5];
  CHAR8       Label[3];
  EFI_STATUS  Status;
  UINTN       Index;

  InvalidCharacters[0] = 0x01;
  InvalidCharacters[1] = 0x1F;
  InvalidCharacters[2] = 0x7F;
  InvalidCharacters[3] = 0x80;
  InvalidCharacters[4] = 0xFF;
  Label[0]             = 'A';
  Label[2]             = '\0';
  for (Index = 0; Index < ARRAY_SIZE (InvalidCharacters); Index++) {
    Label[1] = (CHAR8)InvalidCharacters[Index];
    Status   = RmemAddReservedRange (
                 &mRmemProtocol,
                 0x1000,
                 0x1000,
                 RmemCategoryOther,
                 0,
                 Label
                 );
    UT_ASSERT_STATUS_EQUAL (Status, EFI_INVALID_PARAMETER);
    UT_ASSERT_EQUAL (mEntryCount, 0);
    UT_ASSERT_EQUAL (mCurrentTpl, TPL_APPLICATION);
    UT_ASSERT_EQUAL (mRaiseTplCalls, mRestoreTplCalls);
  }

  return UNIT_TEST_PASSED;
}

/**
  Tests the publisher's registration capacity boundary.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
CapacityIsEnforced (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS  Status;
  UINT32      Index;

  for (Index = 0; Index < RMEM_MAX_ENTRIES; Index++) {
    Status = RmemAddReservedRange (
               &mRmemProtocol,
               (UINT64)Index * 0x1000,
               0x1000,
               RmemCategoryOther,
               0,
               "Reserved"
               );
    UT_ASSERT_STATUS_EQUAL (Status, EFI_SUCCESS);
  }

  Status = RmemAddReservedRange (
             &mRmemProtocol,
             (UINT64)RMEM_MAX_ENTRIES * 0x1000,
             0x1000,
             RmemCategoryOther,
             0,
             "Reserved"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_OUT_OF_RESOURCES);
  UT_ASSERT_EQUAL (mEntryCount, RMEM_MAX_ENTRIES);
  UT_ASSERT_EQUAL (mCurrentTpl, TPL_APPLICATION);
  UT_ASSERT_EQUAL (mRaiseTplCalls, mRestoreTplCalls);

  return UNIT_TEST_PASSED;
}

/**
  Tests that finalization closes reservation registration.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
FinalizationPreventsRegistration (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS  Status;

  mFinalized = TRUE;
  Status     = RmemAddReservedRange (
                 &mRmemProtocol,
                 0x1000,
                 0x1000,
                 RmemCategoryOther,
                 0,
                 "Reserved"
                 );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_ACCESS_DENIED);
  UT_ASSERT_EQUAL (mEntryCount, 0);
  UT_ASSERT_EQUAL (mCurrentTpl, TPL_APPLICATION);
  UT_ASSERT_EQUAL (mRaiseTplCalls, mRestoreTplCalls);

  return UNIT_TEST_PASSED;
}

/**
  Tests the serialized table header, entry, and checksum.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
TableIsSerializedAndInstalled (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  RMEM_ENTRY         *Entry;
  RMEM_TABLE_HEADER  *Table;
  EFI_STATUS         Status;

  Status = RmemAddReservedRange (
             &mRmemProtocol,
             0x1000,
             0x2000,
             RmemCategorySecurity,
             0,
             "Secure"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_SUCCESS);

  Status = RmemPublishTable ();
  UT_ASSERT_STATUS_EQUAL (Status, EFI_SUCCESS);
  UT_ASSERT_EQUAL (mInstalledTableSize, sizeof (mInstalledTable));

  Table = (RMEM_TABLE_HEADER *)mInstalledTable;
  Entry = (RMEM_ENTRY *)(mInstalledTable + Table->EntryOffset);
  UT_ASSERT_EQUAL (Table->Header.Signature, RMEM_TABLE_SIGNATURE);
  UT_ASSERT_EQUAL (Table->Header.Length, sizeof (mInstalledTable));
  UT_ASSERT_EQUAL (Table->Header.Revision, RMEM_TABLE_REVISION);
  UT_ASSERT_EQUAL (Table->EntryCount, 1);
  UT_ASSERT_EQUAL (Table->EntryOffset, sizeof (RMEM_TABLE_HEADER));
  UT_ASSERT_EQUAL (CalculateSum8 (mInstalledTable, mInstalledTableSize), 0);
  UT_ASSERT_EQUAL (Entry->Base, 0x1000);
  UT_ASSERT_EQUAL (Entry->Size, 0x2000);
  UT_ASSERT_EQUAL (Entry->Category, RmemCategorySecurity);
  UT_ASSERT_EQUAL (AsciiStrCmp (Entry->Label, "Secure"), 0);

  return UNIT_TEST_PASSED;
}

/**
  Tests address redaction without losing internal range information.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
HiddenAddressesAreRedacted (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  RMEM_ENTRY  *Entry;
  EFI_STATUS  Status;

  Status = RmemAddReservedRange (
             &mRmemProtocol,
             0x1000,
             0x2000,
             RmemCategorySecurity,
             RMEM_ENTRY_FLAG_ADDRESS_HIDDEN,
             "Secure"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_SUCCESS);
  UT_ASSERT_EQUAL (mEntries[0].Base, 0x1000);

  Status = RmemPublishTable ();
  UT_ASSERT_STATUS_EQUAL (Status, EFI_SUCCESS);
  Entry = (RMEM_ENTRY *)(mInstalledTable + ((RMEM_TABLE_HEADER *)mInstalledTable)->EntryOffset);
  UT_ASSERT_EQUAL (Entry->Base, 0);
  UT_ASSERT_EQUAL (Entry->Flags, RMEM_ENTRY_FLAG_ADDRESS_HIDDEN);

  return UNIT_TEST_PASSED;
}

/**
  Tests overlap validation against actual hidden addresses.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
HiddenRangesStillRejectOverlap (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS  Status;

  Status = RmemAddReservedRange (
             &mRmemProtocol,
             0x1000,
             0x2000,
             RmemCategorySecurity,
             RMEM_ENTRY_FLAG_ADDRESS_HIDDEN,
             "Secure"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_SUCCESS);

  Status = RmemAddReservedRange (
             &mRmemProtocol,
             0x2000,
             0x1000,
             RmemCategoryOther,
             0,
             "Overlap"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_ACCESS_DENIED);

  return UNIT_TEST_PASSED;
}

/**
  Tests missing data, protocol lookup failure, and installation failure.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
PublicationFailuresAreReturned (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS  Status;

  Status = RmemPublishTable ();
  UT_ASSERT_STATUS_EQUAL (Status, EFI_NOT_FOUND);

  Status = RmemAddReservedRange (
             &mRmemProtocol,
             0x1000,
             0x1000,
             RmemCategoryOther,
             0,
             "Reserved"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_SUCCESS);

  mLocateProtocolStatus = EFI_NOT_FOUND;
  Status                = RmemPublishTable ();
  UT_ASSERT_STATUS_EQUAL (Status, EFI_NOT_FOUND);

  mLocateProtocolStatus   = EFI_SUCCESS;
  mInstallAcpiTableStatus = EFI_ACCESS_DENIED;
  Status                  = RmemPublishTable ();
  UT_ASSERT_STATUS_EQUAL (Status, EFI_ACCESS_DENIED);

  return UNIT_TEST_PASSED;
}

/**
  Tests publication of accepted ranges after a registration is rejected.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
RejectedRegistrationDoesNotBlockPublication (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS  Status;

  Status = RmemAddReservedRange (
             &mRmemProtocol,
             0x1001,
             0x1000,
             RmemCategoryOther,
             0,
             "Reserved"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_INVALID_PARAMETER);

  Status = RmemAddReservedRange (
             &mRmemProtocol,
             0x2000,
             0x1000,
             RmemCategoryOther,
             0,
             "Reserved"
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_SUCCESS);

  Status = RmemPublishTable ();
  UT_ASSERT_STATUS_EQUAL (Status, EFI_SUCCESS);

  return UNIT_TEST_PASSED;
}

/**
  Tests finalization, publication, and event cleanup at ReadyToBoot.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
PublicationEventFinalizesRegistration (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_EVENT  Event;

  Event = (EFI_EVENT)(UINTN)3;
  RmemOnPublicationEvent (Event, NULL);
  UT_ASSERT_TRUE (mFinalized);
  UT_ASSERT_EQUAL (mCloseEventCalls, 1);
  UT_ASSERT_EQUAL (mPublicationEvent, NULL);
  UT_ASSERT_EQUAL (mLastRaisedTpl, TPL_NOTIFY);
  UT_ASSERT_EQUAL (mCurrentTpl, TPL_APPLICATION);
  UT_ASSERT_EQUAL (mRaiseTplCalls, 1);
  UT_ASSERT_EQUAL (mRestoreTplCalls, 1);

  return UNIT_TEST_PASSED;
}

/**
  Tests delivery of publication after a complete, protected registration.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
PendingPublicationSeesCompleteRegistration (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS         Status;
  RMEM_TABLE_HEADER  *Table;
  RMEM_ENTRY         *Entry;

  mPublicationPending = TRUE;
  Status              = RmemAddReservedRange (
                          &mRmemProtocol,
                          0x1000,
                          0x1000,
                          RmemCategoryOther,
                          0,
                          "Reserved"
                          );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_SUCCESS);
  UT_ASSERT_TRUE (mFinalized);
  UT_ASSERT_EQUAL (mEntryCount, 1);
  UT_ASSERT_EQUAL (mCurrentTpl, TPL_APPLICATION);
  UT_ASSERT_EQUAL (mInstallAcpiTableTpl, TPL_CALLBACK);
  UT_ASSERT_EQUAL (mRaiseTplCalls, 2);
  UT_ASSERT_EQUAL (mRestoreTplCalls, 2);
  UT_ASSERT_EQUAL (mInstalledTableSize, sizeof (RMEM_TABLE_HEADER) + sizeof (RMEM_ENTRY));
  Table = (RMEM_TABLE_HEADER *)mInstalledTable;
  Entry = (RMEM_ENTRY *)(mInstalledTable + Table->EntryOffset);
  UT_ASSERT_EQUAL (Table->EntryCount, 1);
  UT_ASSERT_EQUAL (Entry->Base, 0x1000);
  UT_ASSERT_EQUAL (Entry->Size, 0x1000);
  UT_ASSERT_EQUAL (AsciiStrCmp (Entry->Label, "Reserved"), 0);
  UT_ASSERT_TRUE (
    IsZeroBuffer (
      &Entry->Label[sizeof ("Reserved")],
      sizeof (Entry->Label) - sizeof ("Reserved")
      )
    );

  return UNIT_TEST_PASSED;
}

/**
  Tests successful installation of the protocol and publication event.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
ProtocolAndEventAreInstalled (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS  Status;

  Status = RmemInstallProtocolAndEvent ();
  UT_ASSERT_STATUS_EQUAL (Status, EFI_SUCCESS);
  UT_ASSERT_EQUAL (mPublicationEvent, (EFI_EVENT)(UINTN)2);
  UT_ASSERT_EQUAL (mUninstallProtocolCalls, 0);

  return UNIT_TEST_PASSED;
}

/**
  Tests protocol cleanup when publication event creation fails.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
ProtocolIsRemovedAfterEventFailure (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS  Status;

  mCreateEventStatus = EFI_OUT_OF_RESOURCES;
  Status             = RmemInstallProtocolAndEvent ();
  UT_ASSERT_STATUS_EQUAL (Status, EFI_OUT_OF_RESOURCES);
  UT_ASSERT_EQUAL (mUninstallProtocolCalls, 1);

  return UNIT_TEST_PASSED;
}

/**
  Tests propagation of registration protocol installation failures.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
ProtocolInstallFailureIsReturned (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS  Status;

  mInstallProtocolStatus = EFI_OUT_OF_RESOURCES;
  Status                 = RmemInstallProtocolAndEvent ();
  UT_ASSERT_STATUS_EQUAL (Status, EFI_OUT_OF_RESOURCES);
  UT_ASSERT_EQUAL (mUninstallProtocolCalls, 0);

  return UNIT_TEST_PASSED;
}

/**
  Tests entry-point failure when the CPU HOB is unavailable.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
EntryPointReturnsAddressInitializationFailure (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS  Status;

  Status = RmemAcpiDxeEntryPoint (NULL, NULL);
  UT_ASSERT_STATUS_EQUAL (Status, EFI_NOT_FOUND);
  UT_ASSERT_EQUAL (mPublicationEvent, NULL);

  return UNIT_TEST_PASSED;
}

/**
  Tests that an empty HOB list is accepted.

  @param[in] Context  Unused test context.
  @return The assertion result.
**/
static
UNIT_TEST_STATUS
EFIAPI
HobImportWithoutRecordsSucceeds (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS  Status;

  Status = RmemImportHobs ();
  UT_ASSERT_STATUS_EQUAL (Status, EFI_SUCCESS);

  return UNIT_TEST_PASSED;
}

/**
  Initializes and runs the RMEM host-test suite.

  @retval EFI_SUCCESS           All test suites passed.
  @retval EFI_OUT_OF_RESOURCES  The test suite could not be created.
  @return A framework initialization or test execution error.
**/
static
EFI_STATUS
EFIAPI
UnitTestingEntry (
  VOID
  )
{
  EFI_STATUS                  Status;
  UNIT_TEST_FRAMEWORK_HANDLE  Framework;
  UNIT_TEST_SUITE_HANDLE      RegistrationTests;

  Framework = NULL;
  Status    = InitUnitTestFramework (
                &Framework,
                UNIT_TEST_APP_NAME,
                gEfiCallerBaseName,
                UNIT_TEST_APP_VERSION
                );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = CreateUnitTestSuite (
             &RegistrationTests,
             Framework,
             "RMEM registration tests",
             "RmemAcpiDxe.Registration",
             NULL,
             NULL
             );
  if (EFI_ERROR (Status)) {
    FreeUnitTestFramework (Framework);
    return EFI_OUT_OF_RESOURCES;
  }

  AddTestCase (
    RegistrationTests,
    "Valid ranges are registered",
    "Valid",
    ValidRangesAreRegistered,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "Registration restores the caller's task priority",
    "RegistrationTpl",
    RegistrationRestoresCallerTpl,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "Duplicate ranges are rejected",
    "Duplicate",
    DuplicateRangesAreRejected,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "Overlapping ranges are rejected",
    "Overlap",
    OverlappingRangesAreRejected,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "Invalid parameters are rejected",
    "Parameters",
    InvalidParametersAreRejected,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "Invalid ranges and categories are rejected",
    "Validation",
    InvalidRangesAndCategoriesAreRejected,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "Maximum-length labels are accepted",
    "LabelBoundary",
    MaximumLengthLabelsAreAccepted,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "Oversized labels are rejected",
    "Label",
    OversizedLabelsAreRejected,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "Missing labels are rejected",
    "RequiredLabel",
    MissingLabelsAreRejected,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "Non-printable label characters are rejected",
    "LabelCharacters",
    InvalidLabelCharactersAreRejected,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "Registration capacity is enforced",
    "Capacity",
    CapacityIsEnforced,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "Finalization prevents registration",
    "Finalized",
    FinalizationPreventsRegistration,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "Table is serialized and installed",
    "Publish",
    TableIsSerializedAndInstalled,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "Hidden addresses are redacted during serialization",
    "HiddenAddress",
    HiddenAddressesAreRedacted,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "Hidden ranges still reject overlap",
    "HiddenOverlap",
    HiddenRangesStillRejectOverlap,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "Publication failures are returned",
    "PublishFailure",
    PublicationFailuresAreReturned,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "Rejected registration does not block publication",
    "RejectedRegistration",
    RejectedRegistrationDoesNotBlockPublication,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "Publication event finalizes registration",
    "Finalize",
    PublicationEventFinalizesRegistration,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "Pending publication sees a complete registration",
    "PendingPublication",
    PendingPublicationSeesCompleteRegistration,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "Protocol and event are installed",
    "ProtocolAndEvent",
    ProtocolAndEventAreInstalled,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "Protocol is removed after event failure",
    "ProtocolCleanup",
    ProtocolIsRemovedAfterEventFailure,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "Protocol install failure is returned",
    "ProtocolFailure",
    ProtocolInstallFailureIsReturned,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "Entry point returns address initialization failure",
    "EntryPointInitialization",
    EntryPointReturnsAddressInitializationFailure,
    ResetRmemState,
    NULL,
    NULL
    );
  AddTestCase (
    RegistrationTests,
    "HOB import without records succeeds",
    "HobImport",
    HobImportWithoutRecordsSucceeds,
    ResetRmemState,
    NULL,
    NULL
    );

  Status = RunAllTestSuites (Framework);
  FreeUnitTestFramework (Framework);
  return Status;
}

#define RmemAcpiDxeUnitTestMain  main

/**
  Provides the standard host application entry point.

  @param[in] Argc  The command-line argument count.
  @param[in] Argv  The command-line argument array.
  @return The unit-test execution status.
**/
INT32
RmemAcpiDxeUnitTestMain (
  IN INT32  Argc,
  IN CHAR8  *Argv[]
  )
{
  return UnitTestingEntry ();
}
