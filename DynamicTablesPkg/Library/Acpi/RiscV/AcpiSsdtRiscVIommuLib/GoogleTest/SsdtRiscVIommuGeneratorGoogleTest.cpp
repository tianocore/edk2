/** @file
  Unit tests for the SSDT RISC-V IOMMU Generator.

  Copyright (c) 2026, SiFive, Inc. All rights reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Reference(s):
    - RISC-V IOMMU Architecture Specification, Version 1.0 (register map)
**/

#include "Base.h"
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <Library/GoogleTestLib.h>

extern "C" {
  #include <Uefi.h>
  #include <Protocol/ConfigurationManagerProtocol.h>
  #include <Library/BaseLib.h>
  #include <Library/BaseMemoryLib.h>
  #include <Library/MemoryAllocationLib.h>
  #include <Library/MetadataObjLib.h>
  #include <AcpiTableGenerator.h>
  #include <ConfigurationManagerObject.h>
  #include <ConfigurationManagerHelper.h>
  #include "GoogleTest/Protocol/MockConfigurationManagerProtocol.h"

  EFI_STATUS
  EFIAPI
  AcpiSsdtRiscVIommuLibConstructor (
    IN EFI_HANDLE        ImageHandle,
    IN EFI_SYSTEM_TABLE  *SystemTable
    );

  EFI_STATUS
  EFIAPI
  AcpiSsdtRiscVIommuLibDestructor (
    IN EFI_HANDLE        ImageHandle,
    IN EFI_SYSTEM_TABLE  *SystemTable
    );

  static ACPI_TABLE_GENERATOR  *gSsdtGenerator = NULL;
  static METADATA_ROOT_HANDLE  mMetadataRoot;

  EFI_STATUS
  RegisterAcpiTableGenerator (
    IN  CONST ACPI_TABLE_GENERATOR  *CONST  TableGenerator
    )
  {
    if (TableGenerator == NULL) {
      return EFI_INVALID_PARAMETER;
    }

    gSsdtGenerator = const_cast<ACPI_TABLE_GENERATOR *>(TableGenerator);
    return EFI_SUCCESS;
  }

  EFI_STATUS
  DeregisterAcpiTableGenerator (
    IN  CONST ACPI_TABLE_GENERATOR  *CONST  TableGenerator
    )
  {
    if (TableGenerator == NULL) {
      return EFI_INVALID_PARAMETER;
    }

    gSsdtGenerator = NULL;
    return EFI_SUCCESS;
  }

  METADATA_ROOT_HANDLE
  EFIAPI
  GetMetadataRoot (
    VOID
    )
  {
    return mMetadataRoot;
  }
}

using namespace testing;

using namespace testing;

#define TOKEN_IOMMU0  ((CM_OBJECT_TOKEN)0x1000)
#define TOKEN_WIRES0  ((CM_OBJECT_TOKEN)0x1001)

/// Byte 0 of an Extended Interrupt resource descriptor (ACPI 6.6, 6.4.3.6).
#define EXTENDED_INTERRUPT_DESCRIPTOR  0x89

class SsdtRiscVIommuGeneratorTest : public ::testing::Test {
protected:
  MockConfigurationManagerProtocol MockConfigMgrProtocol;
  CM_STD_OBJ_CONFIGURATION_MANAGER_INFO CfgMgrInfo = { 0 };
  CM_STD_OBJ_ACPI_TABLE_INFO AcpiTableInfo         = { 0 };
  EFI_ACPI_DESCRIPTION_HEADER *Table               = NULL;
  CM_RISCV_RIMT_IOMMU_INFO Iommu                   = { 0 };
  std::vector<CM_RISCV_RIMT_INTERRUPT_WIRE_INFO> Wires;

  EFI_STATUS
  GetObject (
    IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *This,
    IN  CONST CM_OBJECT_ID                          CmObjectId,
    IN  CONST CM_OBJECT_TOKEN                       Token,
    IN  OUT   CM_OBJ_DESCRIPTOR                     *CmObject
    )
  {
    if (CmObjectId == CREATE_CM_STD_OBJECT_ID (EStdObjCfgMgrInfo)) {
      *CmObject = CM_OBJ_DESCRIPTOR { CmObjectId, sizeof (CfgMgrInfo), &CfgMgrInfo, 1 };
      return EFI_SUCCESS;
    }

    if ((CmObjectId == CREATE_CM_RISCV_OBJECT_ID (ERiscVObjRimtIommuInfo)) &&
        ((Token == CM_NULL_TOKEN) || (Token == TOKEN_IOMMU0)))
    {
      *CmObject = CM_OBJ_DESCRIPTOR { CmObjectId, sizeof (Iommu), &Iommu, 1 };
      return EFI_SUCCESS;
    }

    if ((CmObjectId == CREATE_CM_RISCV_OBJECT_ID (ERiscVObjRimtInterruptWireInfo)) &&
        (Token == TOKEN_WIRES0) && !Wires.empty ())
    {
      *CmObject = CM_OBJ_DESCRIPTOR {
        CmObjectId, (UINT32)(sizeof (Wires[0]) * Wires.size ()), Wires.data (), (UINT32)Wires.size ()
      };
      return EFI_SUCCESS;
    }

    return EFI_NOT_FOUND;
  }

  void
  SetUp (
    ) override
  {
    ON_CALL (MockConfigMgrProtocol, GetObject (_, _, _, _))
      .WillByDefault (Invoke (WRAP_ACCESSOR (GetObject)));
    EXPECT_CALL (MockConfigMgrProtocol, GetObject (_, _, _, _)).Times (AnyNumber ());

    CfgMgrInfo.Revision = CREATE_REVISION (1, 0);
    CopyMem (CfgMgrInfo.OemId, "TESTME", 6);

    MetadataInitializeHandle (&mMetadataRoot);
    ASSERT_EQ (AcpiSsdtRiscVIommuLibConstructor (NULL, NULL), EFI_SUCCESS);
    ASSERT_NE (gSsdtGenerator, nullptr);

    AcpiTableInfo.TableGeneratorId   = CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdSsdtRiscVIommu);
    AcpiTableInfo.AcpiTableSignature = EFI_ACPI_6_6_SECONDARY_SYSTEM_DESCRIPTION_TABLE_SIGNATURE;
    AcpiTableInfo.AcpiTableRevision  = EFI_ACPI_6_6_SECONDARY_SYSTEM_DESCRIPTION_TABLE_REVISION;

    Iommu.Token = TOKEN_IOMMU0;
    CopyMem (Iommu.HardwareId, "RSCV0004", RISCV_HWID_LENGTH);
    Iommu.BaseAddress = 0x10001000;
  }

  void
  TearDown (
    ) override
  {
    if (Table != NULL) {
      gSsdtGenerator->FreeTableResources (gSsdtGenerator, &AcpiTableInfo, gConfigurationManagerProtocol, &Table);
    }

    AcpiSsdtRiscVIommuLibDestructor (NULL, NULL);
    MetadataFreeHandle (mMetadataRoot);
  }

  EFI_STATUS
  Build (
    )
  {
    return gSsdtGenerator->BuildAcpiTable (gSsdtGenerator, &AcpiTableInfo, gConfigurationManagerProtocol, &Table);
  }

  /// Flags byte of the first Extended Interrupt descriptor for Gsi, or -1.
  int
  InterruptFlags (
    UINT32  Gsi
    )
  {
    UINT8   *Aml = (UINT8 *)Table;
    UINT32  Index;

    // 0x89, length 6, flags, count 1, then the 32-bit GSI.
    for (Index = sizeof (EFI_ACPI_DESCRIPTION_HEADER); Index + 9 <= Table->Length; Index++) {
      if ((Aml[Index] == EXTENDED_INTERRUPT_DESCRIPTOR) && (Aml[Index + 1] == 6) &&
          (Aml[Index + 2] == 0) && (Aml[Index + 4] == 1) &&
          (ReadUnaligned32 ((UINT32 *)&Aml[Index + 5]) == Gsi))
      {
        return Aml[Index + 3];
      }
    }

    return -1;
  }
};

/** The register page may end exactly at 4 GiB: its last byte, 0xFFFFFFFF,
    fits a Memory32Fixed descriptor.
*/
TEST_F (SsdtRiscVIommuGeneratorTest, RegistersEndingAt4GiBAccepted) {
  Iommu.BaseAddress = 0xFFFFF000;

  EXPECT_EQ (Build (), EFI_SUCCESS);
  EXPECT_NE (Table, nullptr);
}

/// Control: a register page that crosses 4 GiB needs a QWordMemory descriptor.
TEST_F (SsdtRiscVIommuGeneratorTest, RegistersCrossing4GiBRejected) {
  Iommu.BaseAddress = 0xFFFFF001;

  EXPECT_EQ (Build (), EFI_UNSUPPORTED);
  EXPECT_EQ (Table, nullptr);
}

/// Each wire's Extended Interrupt flags reach its _CRS descriptor unchanged.
TEST_F (SsdtRiscVIommuGeneratorTest, WireFlagsReachCrs) {
  Wires = {
    { 36, EFI_ACPI_EXTENDED_INTERRUPT_FLAG_PRODUCER_CONSUMER_MASK | EFI_ACPI_EXTENDED_INTERRUPT_FLAG_MODE_MASK     },
    { 37, EFI_ACPI_EXTENDED_INTERRUPT_FLAG_PRODUCER_CONSUMER_MASK | EFI_ACPI_EXTENDED_INTERRUPT_FLAG_POLARITY_MASK },
  };
  Iommu.InterruptWireToken = TOKEN_WIRES0;

  ASSERT_EQ (Build (), EFI_SUCCESS);
  EXPECT_EQ (InterruptFlags (36), (int)(EFI_ACPI_EXTENDED_INTERRUPT_FLAG_PRODUCER_CONSUMER_MASK | EFI_ACPI_EXTENDED_INTERRUPT_FLAG_MODE_MASK));
  EXPECT_EQ (InterruptFlags (37), (int)(EFI_ACPI_EXTENDED_INTERRUPT_FLAG_PRODUCER_CONSUMER_MASK | EFI_ACPI_EXTENDED_INTERRUPT_FLAG_POLARITY_MASK));
}

/// A PCIe IOMMU is a PCI function: with no platform IOMMU there is no SSDT.
TEST_F (SsdtRiscVIommuGeneratorTest, PcieIommuOnlyNotFound) {
  Iommu.Flags = BIT0;

  EXPECT_EQ (Build (), EFI_NOT_FOUND);
  EXPECT_EQ (Table, nullptr);
}

int
main (
  int   argc,
  char  *argv[]
  )
{
  testing::InitGoogleTest (&argc, argv);
  return RUN_ALL_TESTS ();
}
