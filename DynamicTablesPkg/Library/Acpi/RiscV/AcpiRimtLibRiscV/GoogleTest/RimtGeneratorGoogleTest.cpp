/** @file
  Unit tests for the RIMT Generator.

  Copyright (c) 2026, SiFive, Inc. All rights reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Reference(s):
    - RISC-V IO Mapping Table (RIMT) Specification, Version v1.0
**/

#include "Base.h"
#include <map>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <Library/GoogleTestLib.h>

extern "C" {
  #include <Uefi.h>
  #include <IndustryStandard/RiscVIoMappingTable.h>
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
  AcpiRimtLibConstructor (
    IN EFI_HANDLE        ImageHandle,
    IN EFI_SYSTEM_TABLE  *SystemTable
    );

  EFI_STATUS
  EFIAPI
  AcpiRimtLibDestructor (
    IN EFI_HANDLE        ImageHandle,
    IN EFI_SYSTEM_TABLE  *SystemTable
    );

  static ACPI_TABLE_GENERATOR  *gRimtGenerator = NULL;
  static METADATA_ROOT_HANDLE  mMetadataRoot;

  EFI_STATUS
  RegisterAcpiTableGenerator (
    IN  CONST ACPI_TABLE_GENERATOR  *CONST  TableGenerator
    )
  {
    if (TableGenerator == NULL) {
      return EFI_INVALID_PARAMETER;
    }

    gRimtGenerator = const_cast<ACPI_TABLE_GENERATOR *>(TableGenerator);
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

    gRimtGenerator = NULL;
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

#define TOKEN_IOMMU0  ((CM_OBJECT_TOKEN)0x1000)
#define TOKEN_WIRES0  ((CM_OBJECT_TOKEN)0x1001)
#define TOKEN_DOMAIN  ((CM_OBJECT_TOKEN)0x1002)
#define TOKEN_RC0     ((CM_OBJECT_TOKEN)0x2000)
#define TOKEN_RC1     ((CM_OBJECT_TOKEN)0x2001)
#define TOKEN_MAPS0   ((CM_OBJECT_TOKEN)0x3000)
#define TOKEN_MAPS1   ((CM_OBJECT_TOKEN)0x3001)
#define TOKEN_MAPS2   ((CM_OBJECT_TOKEN)0x3002)
#define TOKEN_DEV0    ((CM_OBJECT_TOKEN)0x4000)

/** A Configuration Manager that serves the objects a test installs, keyed
    by (object ID, token); a CM_NULL_TOKEN request returns the whole list.
*/
class RimtGeneratorTest : public ::testing::Test {
protected:
  MockConfigurationManagerProtocol MockConfigMgrProtocol;
  CM_STD_OBJ_CONFIGURATION_MANAGER_INFO CfgMgrInfo = { 0 };
  CM_STD_OBJ_ACPI_TABLE_INFO AcpiTableInfo         = { 0 };
  EFI_ACPI_DESCRIPTION_HEADER *Table               = NULL;

  std::vector<CM_RISCV_RIMT_IOMMU_INFO> IommuNodes;
  std::vector<CM_RISCV_RIMT_PCIE_RC_INFO> Rcs;
  std::vector<CM_RISCV_RIMT_PLATFORM_DEVICE_INFO> Devs;
  std::vector<CM_ARCH_COMMON_PROXIMITY_DOMAIN_INFO> Domains;
  std::map<CM_OBJECT_TOKEN, std::vector<CM_RISCV_RIMT_INTERRUPT_WIRE_INFO> > Wires;
  std::map<CM_OBJECT_TOKEN, std::vector<CM_RISCV_RIMT_ID_MAPPING_INFO> > Maps;

  template <typename T>
  static EFI_STATUS
  Serve (
    CM_OBJECT_ID       Id,
    std::vector<T>     &List,
    CM_OBJECT_TOKEN    Token,
    CM_OBJ_DESCRIPTOR  *CmObject
    )
  {
    if (List.empty ()) {
      return EFI_NOT_FOUND;
    }

    if (Token == CM_NULL_TOKEN) {
      *CmObject = CM_OBJ_DESCRIPTOR { Id, (UINT32)(sizeof (T) * List.size ()), List.data (), (UINT32)List.size () };
      return EFI_SUCCESS;
    }

    for (auto &Obj : List) {
      if (Obj.Token == Token) {
        *CmObject = CM_OBJ_DESCRIPTOR { Id, sizeof (T), &Obj, 1 };
        return EFI_SUCCESS;
      }
    }

    return EFI_NOT_FOUND;
  }

  template <typename T>
  static EFI_STATUS
  ServeArray (
    CM_OBJECT_ID                                Id,
    std::map<CM_OBJECT_TOKEN, std::vector<T> >  &Arrays,
    CM_OBJECT_TOKEN                             Token,
    CM_OBJ_DESCRIPTOR                           *CmObject
    )
  {
    auto  It = Arrays.find (Token);

    if (It == Arrays.end ()) {
      return EFI_NOT_FOUND;
    }

    *CmObject = CM_OBJ_DESCRIPTOR { Id, (UINT32)(sizeof (T) * It->second.size ()), It->second.data (), (UINT32)It->second.size () };
    return EFI_SUCCESS;
  }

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

    if (CmObjectId == CREATE_CM_RISCV_OBJECT_ID (ERiscVObjRimtIommuInfo)) {
      return Serve (CmObjectId, IommuNodes, Token, CmObject);
    }

    if (CmObjectId == CREATE_CM_RISCV_OBJECT_ID (ERiscVObjRimtPcieRcInfo)) {
      return Serve (CmObjectId, Rcs, Token, CmObject);
    }

    if (CmObjectId == CREATE_CM_RISCV_OBJECT_ID (ERiscVObjRimtPlatformDeviceInfo)) {
      return Serve (CmObjectId, Devs, Token, CmObject);
    }

    if (CmObjectId == CREATE_CM_RISCV_OBJECT_ID (ERiscVObjRimtInterruptWireInfo)) {
      return ServeArray (CmObjectId, Wires, Token, CmObject);
    }

    if (CmObjectId == CREATE_CM_RISCV_OBJECT_ID (ERiscVObjRimtIdMappingInfo)) {
      return ServeArray (CmObjectId, Maps, Token, CmObject);
    }

    if (CmObjectId == CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjProximityDomainInfo)) {
      for (auto &Domain : Domains) {
        *CmObject = CM_OBJ_DESCRIPTOR { CmObjectId, sizeof (Domain), &Domain, 1 };
        return (Token == TOKEN_DOMAIN) ? EFI_SUCCESS : EFI_NOT_FOUND;
      }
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
    ASSERT_EQ (AcpiRimtLibConstructor (NULL, NULL), EFI_SUCCESS);
    ASSERT_NE (gRimtGenerator, nullptr);

    AcpiTableInfo.TableGeneratorId   = CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdRimt);
    AcpiTableInfo.AcpiTableSignature = EFI_ACPI_6_6_RIMT_TABLE_SIGNATURE;
    AcpiTableInfo.AcpiTableRevision  = EFI_ACPI_6_6_RIMT_STRUCTURE_VERSION;

    // One platform IOMMU: an edge/active-high and a level/active-low wire,
    // in proximity domain 7.
    CM_RISCV_RIMT_IOMMU_INFO  Iommu = { 0 };

    Iommu.Token = TOKEN_IOMMU0;
    CopyMem (Iommu.HardwareId, "RSCV0004", RISCV_HWID_LENGTH);
    Iommu.BaseAddress          = 0x10001000;
    Iommu.ProximityDomainToken = TOKEN_DOMAIN;
    Iommu.InterruptWireToken   = TOKEN_WIRES0;
    IommuNodes.push_back (Iommu);

    Wires[TOKEN_WIRES0] = {
      { 36, EFI_ACPI_EXTENDED_INTERRUPT_FLAG_PRODUCER_CONSUMER_MASK | EFI_ACPI_EXTENDED_INTERRUPT_FLAG_MODE_MASK     },
      { 37, EFI_ACPI_EXTENDED_INTERRUPT_FLAG_PRODUCER_CONSUMER_MASK | EFI_ACPI_EXTENDED_INTERRUPT_FLAG_POLARITY_MASK },
    };

    CM_ARCH_COMMON_PROXIMITY_DOMAIN_INFO  Domain = { 0 };

    Domain.GenerateDomainId = FALSE;
    Domain.DomainId         = 7;
    Domains.push_back (Domain);
  }

  void
  TearDown (
    ) override
  {
    if (Table != NULL) {
      gRimtGenerator->FreeTableResources (gRimtGenerator, &AcpiTableInfo, gConfigurationManagerProtocol, &Table);
    }

    AcpiRimtLibDestructor (NULL, NULL);
    MetadataFreeHandle (mMetadataRoot);
  }

  void
  AddRc (
    CM_OBJECT_TOKEN                             Token,
    UINT16                                      Segment,
    CM_OBJECT_TOKEN                             MapToken,
    std::vector<CM_RISCV_RIMT_ID_MAPPING_INFO>  MapList
    )
  {
    CM_RISCV_RIMT_PCIE_RC_INFO  Rc = { 0 };

    Rc.Token             = Token;
    Rc.PcieSegmentNumber = Segment;
    Rc.IdMappingToken    = MapToken;
    Rcs.push_back (Rc);
    Maps[MapToken] = MapList;
  }

  EFI_STATUS
  Build (
    )
  {
    return gRimtGenerator->BuildAcpiTable (gRimtGenerator, &AcpiTableInfo, gConfigurationManagerProtocol, &Table);
  }
};

/// An ID mapping of NumIds source IDs from Base to IOMMU 0.
static CM_RISCV_RIMT_ID_MAPPING_INFO
Map (
  UINT32  Base,
  UINT32  NumIds
  )
{
  return CM_RISCV_RIMT_ID_MAPPING_INFO { Base, NumIds, Base, TOKEN_IOMMU0, 0 };
}

/** Node layout, the wire flag conversion (Table 4 is the opposite sense of
    the Extended Interrupt flags) and the Proximity Domain flag.
*/
TEST_F (RimtGeneratorTest, LayoutAndFlags) {
  CM_RISCV_RIMT_PLATFORM_DEVICE_INFO  Dev = { 0 };

  AddRc (TOKEN_RC0, 0, TOKEN_MAPS0, { Map (0, 0x10000) });
  Rcs[0].Flags = 1U << RIMT_PCIERC_FLAGS_ATS_BIT_OFFSET;
  Dev.Token    = TOKEN_DEV0;
  AsciiStrCpyS (Dev.DeviceObjectName, sizeof (Dev.DeviceObjectName), "\\_SB.DEV0");
  Dev.IdMappingToken = TOKEN_MAPS2;
  Devs.push_back (Dev);
  Maps[TOKEN_MAPS2] = { Map (0x20000, 1) };

  ASSERT_EQ (Build (), EFI_SUCCESS);

  UINT8                                               *Base  = (UINT8 *)Table;
  EFI_ACPI_6_6_RIMT_STRUCTURE                         *Rimt  = (EFI_ACPI_6_6_RIMT_STRUCTURE *)Table;
  UINT32                                              Offset = Rimt->OffsetToRimtNodeArray;
  EFI_ACPI_6_6_RIMT_IOMMU_NODE_STRUCTURE              *Iommu = (EFI_ACPI_6_6_RIMT_IOMMU_NODE_STRUCTURE *)(Base + Offset);
  EFI_ACPI_6_6_RIMT_INTERRUPT_WIRE_STRUCTURE          *Wire;
  EFI_ACPI_6_6_RIMT_PCIE_ROOT_COMPLEX_NODE_STRUCTURE  *Rc;
  EFI_ACPI_6_6_RIMT_PLATFORM_DEVICE_NODE_STRUCTURE    *Plat;
  EFI_ACPI_6_6_RIMT_ID_MAPPING_STRUCTURE              *IdMap;

  EXPECT_EQ (Rimt->NumberOfRimtNodes, 3U);
  EXPECT_EQ (Offset, sizeof (EFI_ACPI_6_6_RIMT_STRUCTURE));

  EXPECT_EQ (Iommu->Header.Type, RimtNodeIommu);
  EXPECT_EQ (Iommu->Header.Id, 0);
  EXPECT_EQ (Iommu->BaseAddress, 0x10001000ULL);
  EXPECT_EQ (Iommu->Flags, 1U << RIMT_IOMMU_FLAGS_PROXIMITY_DOMAIN_BIT_OFFSET);
  EXPECT_EQ (Iommu->ProximityDomain, 7U);
  ASSERT_EQ (Iommu->NumberOfInterruptWires, 2);
  Wire = (EFI_ACPI_6_6_RIMT_INTERRUPT_WIRE_STRUCTURE *)((UINT8 *)Iommu + Iommu->InterruptWireArrayOffset);
  EXPECT_EQ (Wire[0].InterruptNumber, 36U);
  EXPECT_EQ (Wire[0].Flags, (UINT32)BIT1);        // Edge, active high.
  EXPECT_EQ (Wire[1].InterruptNumber, 37U);
  EXPECT_EQ (Wire[1].Flags, (UINT32)BIT0);        // Level, active low.

  Offset += Iommu->Header.Length;
  Rc      = (EFI_ACPI_6_6_RIMT_PCIE_ROOT_COMPLEX_NODE_STRUCTURE *)(Base + Offset);
  EXPECT_EQ (Rc->Header.Type, RimtNodePcieRc);
  EXPECT_EQ (Rc->Header.Id, 1);
  EXPECT_EQ (Rc->Flags, 1U << RIMT_PCIERC_FLAGS_ATS_BIT_OFFSET);
  ASSERT_EQ (Rc->NumberOfIdMappings, 1);
  IdMap = (EFI_ACPI_6_6_RIMT_ID_MAPPING_STRUCTURE *)((UINT8 *)Rc + Rc->IdMappingArrayOffset);
  EXPECT_EQ (IdMap->NumberOfIDs, 0x10000U);
  EXPECT_EQ (IdMap->DestinationIommuOffset, sizeof (EFI_ACPI_6_6_RIMT_STRUCTURE));

  Offset += Rc->Header.Length;
  Plat    = (EFI_ACPI_6_6_RIMT_PLATFORM_DEVICE_NODE_STRUCTURE *)(Base + Offset);
  EXPECT_EQ (Plat->Header.Type, RimtNodePlatform);
  EXPECT_EQ (Plat->Header.Id, 2);
  EXPECT_STREQ (Plat->DeviceObjectName, "\\_SB.DEV0");
  EXPECT_EQ (Plat->IdMappingArrayOffset % 4, 0);
  ASSERT_EQ (Plat->NumberOfIdMappings, 1);
  IdMap = (EFI_ACPI_6_6_RIMT_ID_MAPPING_STRUCTURE *)((UINT8 *)Plat + Plat->IdMappingArrayOffset);
  EXPECT_EQ (IdMap->SourceIdBase, 0x20000U);

  EXPECT_EQ (Offset + Plat->Header.Length, Table->Length);
}

/** RIMT section 2.1.2: root complexes sharing a PCIe segment must not have
    overlapping source ID ranges.
*/
TEST_F (RimtGeneratorTest, SameSegmentOverlapRejected) {
  AddRc (TOKEN_RC0, 0, TOKEN_MAPS0, { Map (0x000, 0x100) });
  AddRc (TOKEN_RC1, 0, TOKEN_MAPS1, { Map (0x080, 0x100) });

  EXPECT_EQ (Build (), EFI_INVALID_PARAMETER);
  EXPECT_EQ (Table, nullptr);
}

/// Control: the same ranges on different segments do not conflict.
TEST_F (RimtGeneratorTest, OtherSegmentSameRangeAccepted) {
  AddRc (TOKEN_RC0, 0, TOKEN_MAPS0, { Map (0x000, 0x100) });
  AddRc (TOKEN_RC1, 1, TOKEN_MAPS1, { Map (0x080, 0x100) });

  EXPECT_EQ (Build (), EFI_SUCCESS);
}

/// Control: adjacent ranges on one segment do not overlap (NumIds is a count).
TEST_F (RimtGeneratorTest, SameSegmentAdjacentAccepted) {
  AddRc (TOKEN_RC0, 0, TOKEN_MAPS0, { Map (0x000, 0x100) });
  AddRc (TOKEN_RC1, 0, TOKEN_MAPS1, { Map (0x100, 0x100) });

  EXPECT_EQ (Build (), EFI_SUCCESS);
}

/// The generator owns the Proximity Domain flag: a CM object may not set it.
TEST_F (RimtGeneratorTest, IommuProximityFlagFromCmRejected) {
  AddRc (TOKEN_RC0, 0, TOKEN_MAPS0, { Map (0, 0x100) });
  IommuNodes[0].Flags = 1U << RIMT_IOMMU_FLAGS_PROXIMITY_DOMAIN_BIT_OFFSET;

  EXPECT_EQ (Build (), EFI_INVALID_PARAMETER);
}

/// An unterminated device object name is refused, not read past.
TEST_F (RimtGeneratorTest, UnterminatedDeviceNameRejected) {
  CM_RISCV_RIMT_PLATFORM_DEVICE_INFO  Dev;

  SetMem (&Dev, sizeof (Dev), 'A');
  Dev.Token          = TOKEN_DEV0;
  Dev.IdMappingToken = TOKEN_MAPS2;
  Devs.push_back (Dev);
  Maps[TOKEN_MAPS2] = { Map (0, 1) };

  EXPECT_EQ (Build (), EFI_INVALID_PARAMETER);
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
