/** @file
  Unit tests for SSDT PCIe Generator

  Copyright (c) 2026, Google LLC. All rights reserved. <BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include "Base.h"
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <Library/GoogleTestLib.h>
#include <Library/AmlGoogleTestLib.h>
#include <map>
#include <vector>

extern "C" {
  #include <Uefi.h>
  #include <Protocol/ConfigurationManagerProtocol.h>
  #include <Library/FunctionMockLib.h>
  #include <Library/BaseLib.h>
  #include <Library/BaseMemoryLib.h>
  #include <Library/DebugLib.h>
  #include <Library/MemoryAllocationLib.h>
  #include <Library/AcpiHelperLib.h>
  #include <Library/TableHelperLib.h>
  #include <Library/MetadataObjLib.h>
  #include <Library/MetadataHandlerLib.h>
  #include <AcpiTableGenerator.h>
  #include <ConfigurationManagerObject.h>
  #include <ConfigurationManagerHelper.h>
  #include <StandardNameSpaceObjects.h>
  #include <IndustryStandard/Acpi64.h>
  #include "GoogleTest/Protocol/MockConfigurationManagerProtocol.h"
  #include "Library/Common/MetadataHandlerLib/MetadataHandler.h"

  EFI_STATUS
  EFIAPI
  AcpiSsdtPcieLibConstructor (
    IN EFI_HANDLE        ImageHandle,
    IN EFI_SYSTEM_TABLE  *SystemTable
    );

  EFI_STATUS
  EFIAPI
  AcpiSsdtPcieLibDestructor (
    IN EFI_HANDLE        ImageHandle,
    IN EFI_SYSTEM_TABLE  *SystemTable
    );

  // Global generator instance
  static ACPI_TABLE_GENERATOR  *gSsdtPcieGenerator = NULL;

  static METADATA_ROOT_HANDLE  mMetadataRoot;

  // C++ wrapper functions for C linkage functions
  EFI_STATUS
  RegisterAcpiTableGenerator (
    IN  CONST ACPI_TABLE_GENERATOR  *CONST  TableGenerator
    )
  {
    if (TableGenerator == NULL) {
      return EFI_INVALID_PARAMETER;
    }

    gSsdtPcieGenerator = const_cast<ACPI_TABLE_GENERATOR *>(TableGenerator);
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

    gSsdtPcieGenerator = NULL;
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
using ::testing::_;
using ::testing::DoAll;
using ::testing::Invoke;
using ::testing::Return;
using ::testing::SetArgPointee;

namespace {
constexpr CM_OBJECT_TOKEN  kAddressMapRefToken     = 0x100;
constexpr CM_OBJECT_TOKEN  kAddressMapToken        = 0x101;
constexpr CM_OBJECT_TOKEN  kProximityTokenBase     = 0x200;
constexpr CM_OBJECT_TOKEN  kCxlHostBridgeTokenBase = 0x300;
constexpr GUID             kPcieOscUuid            = {
  0x33db4d5b, 0x1ff7, 0x401c, { 0x96, 0x57, 0x74, 0x41, 0xc0, 0x3d, 0xd7, 0x66 }
};
constexpr GUID             kCxlOscUuid = {
  0x68f2d50b, 0xc469, 0x4d8a, { 0xbd, 0x3d, 0x94, 0x1a, 0x10, 0x3f, 0xd3, 0xfc }
};
} // namespace

class SsdtPcieGeneratorTest : public ::testing::Test {
protected:
  MockConfigurationManagerProtocol MockConfigMgrProtocol;
  CM_STD_OBJ_CONFIGURATION_MANAGER_INFO CfgMgrInfo = { 0 };
  CM_STD_OBJ_ACPI_TABLE_INFO mAcpiTableInfo        = { 0 };

  std::vector<CM_ARCH_COMMON_PCI_CONFIG_SPACE_INFO> mPciConfigSpaceInfo;
  std::map<CM_OBJECT_TOKEN, CM_ARCH_COMMON_PROXIMITY_DOMAIN_INFO> mProximityDomainInfo;
  std::map<CM_OBJECT_TOKEN, CM_ARCH_COMMON_CXL_HOST_BRIDGE_INFO> mCxlHostBridgeInfo;
  CM_ARCH_COMMON_OBJ_REF mAddressMapRef;
  CM_ARCH_COMMON_PCI_ADDRESS_MAP_INFO mAddressMapInfo;

  EFI_ACPI_DESCRIPTION_HEADER **mTableList = nullptr;
  UINTN mTableCount                        = 0;

  void
  SetUp (
    ) override
  {
    ON_CALL (MockConfigMgrProtocol, GetObject (_, _, _, _))
      .WillByDefault (Return (EFI_NOT_FOUND));

    CfgMgrInfo.Revision = CREATE_REVISION (1, 0);
    CfgMgrInfo.OemId[0] = 'T';
    CfgMgrInfo.OemId[1] = 'E';
    CfgMgrInfo.OemId[2] = 'S';
    CfgMgrInfo.OemId[3] = 'T';
    CfgMgrInfo.OemId[4] = 'M';
    CfgMgrInfo.OemId[5] = 'E';

    ZeroMem (&mAddressMapRef, sizeof (mAddressMapRef));
    mAddressMapRef.ReferenceToken = kAddressMapToken;

    ZeroMem (&mAddressMapInfo, sizeof (mAddressMapInfo));
    mAddressMapInfo.SpaceCode   = 2; // PCI_SS_M32
    mAddressMapInfo.PciAddress  = 0x10000000ULL;
    mAddressMapInfo.CpuAddress  = 0x10000000ULL;
    mAddressMapInfo.AddressSize = 0x10000000ULL;

    EXPECT_CALL (
      MockConfigMgrProtocol,
      GetObject (_, CREATE_CM_STD_OBJECT_ID (EStdObjCfgMgrInfo), CM_NULL_TOKEN, _)
      )
      .WillRepeatedly (
         DoAll (
           SetArgPointee<3>(
             CM_OBJ_DESCRIPTOR {
      CREATE_CM_STD_OBJECT_ID (EStdObjCfgMgrInfo),
      sizeof (CM_STD_OBJ_CONFIGURATION_MANAGER_INFO),
      &CfgMgrInfo,
      1
    }
             ),
           Return (EFI_SUCCESS)
           )
         );

    EXPECT_CALL (
      MockConfigMgrProtocol,
      GetObject (
        _,
        CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjPciConfigSpaceInfo),
        CM_NULL_TOKEN,
        _
        )
      )
      .WillRepeatedly (
         Invoke (WRAP_ACCESSOR (GetPciConfigSpaceInfo))
         );

    EXPECT_CALL (
      MockConfigMgrProtocol,
      GetObject (
        _,
        CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjCmRef),
        kAddressMapRefToken,
        _
        )
      )
      .WillRepeatedly (
         DoAll (
           SetArgPointee<3>(
             CM_OBJ_DESCRIPTOR {
      CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjCmRef),
      sizeof (CM_ARCH_COMMON_OBJ_REF),
      &mAddressMapRef,
      1
    }
             ),
           Return (EFI_SUCCESS)
           )
         );

    EXPECT_CALL (
      MockConfigMgrProtocol,
      GetObject (
        _,
        CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjPciAddressMapInfo),
        kAddressMapToken,
        _
        )
      )
      .WillRepeatedly (
         DoAll (
           SetArgPointee<3>(
             CM_OBJ_DESCRIPTOR {
      CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjPciAddressMapInfo),
      sizeof (CM_ARCH_COMMON_PCI_ADDRESS_MAP_INFO),
      &mAddressMapInfo,
      1
    }
             ),
           Return (EFI_SUCCESS)
           )
         );

    EXPECT_CALL (
      MockConfigMgrProtocol,
      GetObject (
        _,
        CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjProximityDomainInfo),
        _,
        _
        )
      )
      .WillRepeatedly (
         Invoke (WRAP_ACCESSOR (GetProximityDomainInfo))
         );

    EXPECT_CALL (
      MockConfigMgrProtocol,
      GetObject (
        _,
        CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjCxlHostBridgeInfo),
        _,
        _
        )
      )
      .WillRepeatedly (
         Invoke (WRAP_ACCESSOR (GetCxlHostBridgeInfo))
         );

    EXPECT_EQ (AcpiSsdtPcieLibConstructor (NULL, NULL), EFI_SUCCESS);
    ASSERT_NE (gSsdtPcieGenerator, nullptr);

    mAcpiTableInfo.TableGeneratorId   = CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdSsdtPciExpress);
    mAcpiTableInfo.AcpiTableSignature = EFI_ACPI_6_3_SECONDARY_SYSTEM_DESCRIPTION_TABLE_SIGNATURE;
    mAcpiTableInfo.AcpiTableRevision  = EFI_ACPI_6_3_SECONDARY_SYSTEM_DESCRIPTION_TABLE_REVISION;

    EXPECT_EQ (MetadataInitializeHandle (&mMetadataRoot), EFI_SUCCESS);
  }

  void
  TearDown (
    ) override
  {
    if ((mTableList != nullptr) && (mTableCount > 0)) {
      EXPECT_EQ (
        gSsdtPcieGenerator->FreeTableResourcesEx (
                              gSsdtPcieGenerator,
                              &mAcpiTableInfo,
                              gConfigurationManagerProtocol,
                              &mTableList,
                              mTableCount
                              ),
        EFI_SUCCESS
        );
      mTableList  = nullptr;
      mTableCount = 0;
    }

    AcpiSsdtPcieLibDestructor (NULL, NULL);
    MetadataFreeHandle (mMetadataRoot);
  }

  VOID
  AddProximityDomain (
    CM_OBJECT_TOKEN  Token,
    BOOLEAN          GenerateDomainId,
    UINT32           DomainId
    )
  {
    CM_ARCH_COMMON_PROXIMITY_DOMAIN_INFO  Info;

    ZeroMem (&Info, sizeof (Info));
    Info.GenerateDomainId       = GenerateDomainId;
    Info.DomainId               = DomainId;
    mProximityDomainInfo[Token] = Info;
  }

  VOID
  AddCxlHostBridge (
    CM_OBJECT_TOKEN  Token,
    UINT32           Uid,
    UINT32           Version               = 1,
    UINT64           ComponentRegisterBase = 0x5000000000ULL
    )
  {
    CM_ARCH_COMMON_CXL_HOST_BRIDGE_INFO  Info;

    ZeroMem (&Info, sizeof (Info));
    Info.Token                 = Token;
    Info.Uid                   = Uid;
    Info.Version               = Version;
    Info.ComponentRegisterBase = ComponentRegisterBase;
    mCxlHostBridgeInfo[Token]  = Info;
  }

  VOID
  AddPciSegment (
    UINT16           SegmentGroupNumber,
    CM_OBJECT_TOKEN  ProximityDomainToken,
    CM_OBJECT_TOKEN  CxlHostBridgeToken = CM_NULL_TOKEN
    )
  {
    CM_ARCH_COMMON_PCI_CONFIG_SPACE_INFO  Info;

    ZeroMem (&Info, sizeof (Info));
    Info.BaseAddress           = 0x4000000000ULL + (static_cast<UINT64>(SegmentGroupNumber) * 0x10000000ULL);
    Info.PciSegmentGroupNumber = SegmentGroupNumber;
    Info.StartBusNumber        = 0;
    Info.EndBusNumber          = 0xFF;
    Info.AddressMapToken       = kAddressMapRefToken;
    Info.InterruptMapToken     = CM_NULL_TOKEN;
    Info.RootPortInfoToken     = CM_NULL_TOKEN;
    Info.ProximityDomainToken  = ProximityDomainToken;
    Info.CxlHostBridgeToken    = CxlHostBridgeToken;
    mPciConfigSpaceInfo.push_back (Info);
  }

  EFI_STATUS
  GetPciConfigSpaceInfo (
    IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *This,
    IN  CONST CM_OBJECT_ID                          CmObjectId,
    IN  CONST CM_OBJECT_TOKEN                       Token,
    IN  OUT   CM_OBJ_DESCRIPTOR                     *CmObject
    )
  {
    (void)This;
    (void)CmObjectId;
    (void)Token;

    if (CmObject == nullptr) {
      return EFI_INVALID_PARAMETER;
    }

    if (mPciConfigSpaceInfo.empty ()) {
      return EFI_NOT_FOUND;
    }

    *CmObject = CM_OBJ_DESCRIPTOR {
      CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjPciConfigSpaceInfo),
      static_cast<UINT32>(sizeof (CM_ARCH_COMMON_PCI_CONFIG_SPACE_INFO) * mPciConfigSpaceInfo.size ()),
      mPciConfigSpaceInfo.data (),
      static_cast<UINT32>(mPciConfigSpaceInfo.size ())
    };

    return EFI_SUCCESS;
  }

  EFI_STATUS
  GetProximityDomainInfo (
    IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *This,
    IN  CONST CM_OBJECT_ID                          CmObjectId,
    IN  CONST CM_OBJECT_TOKEN                       Token,
    IN  OUT   CM_OBJ_DESCRIPTOR                     *CmObject
    )
  {
    (void)This;
    (void)CmObjectId;

    if (CmObject == nullptr) {
      return EFI_INVALID_PARAMETER;
    }

    auto  It = mProximityDomainInfo.find (Token);

    if (It == mProximityDomainInfo.end ()) {
      return EFI_NOT_FOUND;
    }

    *CmObject = CM_OBJ_DESCRIPTOR {
      CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjProximityDomainInfo),
      sizeof (CM_ARCH_COMMON_PROXIMITY_DOMAIN_INFO),
      &It->second,
      1
    };

    return EFI_SUCCESS;
  }

  EFI_STATUS
  GetCxlHostBridgeInfo (
    IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *This,
    IN  CONST CM_OBJECT_ID                          CmObjectId,
    IN  CONST CM_OBJECT_TOKEN                       Token,
    IN  OUT   CM_OBJ_DESCRIPTOR                     *CmObject
    )
  {
    (void)This;
    (void)CmObjectId;

    if (CmObject == nullptr) {
      return EFI_INVALID_PARAMETER;
    }

    auto  It = mCxlHostBridgeInfo.find (Token);

    if (It == mCxlHostBridgeInfo.end ()) {
      return EFI_NOT_FOUND;
    }

    *CmObject = CM_OBJ_DESCRIPTOR {
      CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjCxlHostBridgeInfo),
      sizeof (CM_ARCH_COMMON_CXL_HOST_BRIDGE_INFO),
      &It->second,
      1
    };

    return EFI_SUCCESS;
  }

  VOID
  ValidateSsdtHeader (
    IN CONST EFI_ACPI_DESCRIPTION_HEADER  *Table
    )
  {
    ASSERT_NE (Table, nullptr);
    EXPECT_EQ (
      Table->Signature,
      static_cast<UINT32>(EFI_ACPI_6_3_SECONDARY_SYSTEM_DESCRIPTION_TABLE_SIGNATURE)
      );
    EXPECT_GT (Table->Length, sizeof (EFI_ACPI_DESCRIPTION_HEADER));
    EXPECT_EQ (CalculateCheckSum8 (reinterpret_cast<CONST UINT8 *>(Table), Table->Length), 0U);
  }
};

TEST_F (SsdtPcieGeneratorTest, NoProximityDomainTest) {
  AddPciSegment (0, CM_NULL_TOKEN);

  EXPECT_EQ (
    gSsdtPcieGenerator->BuildAcpiTableEx (
                          gSsdtPcieGenerator,
                          &mAcpiTableInfo,
                          gConfigurationManagerProtocol,
                          &mTableList,
                          &mTableCount
                          ),
    EFI_SUCCESS
    );

  ASSERT_EQ (mTableCount, 1U);
  ValidateSsdtHeader (mTableList[0]);
  ExpectAmlNameInteger (mTableList[0], "\\_SB_.PCI0._UID", 0);
  ExpectAmlNameInteger (mTableList[0], "\\_SB_.PCI0._SEG", 0);
  ExpectAmlNameInteger (mTableList[0], "\\_SB_.PCI0._BBN", 0);
  ExpectAmlNameInteger (mTableList[0], "\\_SB_.PCI0._CCA", 1);
  ExpectAmlNodeAbsent (mTableList[0], "\\_SB_.PCI0._PXM");
}

TEST_F (SsdtPcieGeneratorTest, ExplicitProximityDomainTest) {
  AddProximityDomain (kProximityTokenBase + 0, FALSE, 0);
  AddProximityDomain (kProximityTokenBase + 1, FALSE, 1);
  AddProximityDomain (kProximityTokenBase + 2, FALSE, 42);
  AddProximityDomain (kProximityTokenBase + 3, FALSE, 0x1234);
  AddProximityDomain (kProximityTokenBase + 4, FALSE, 0x12345678);

  AddPciSegment (0, kProximityTokenBase + 0);
  AddPciSegment (1, kProximityTokenBase + 1);
  AddPciSegment (2, kProximityTokenBase + 2);
  AddPciSegment (3, kProximityTokenBase + 3);
  AddPciSegment (4, kProximityTokenBase + 4);

  EXPECT_EQ (
    gSsdtPcieGenerator->BuildAcpiTableEx (
                          gSsdtPcieGenerator,
                          &mAcpiTableInfo,
                          gConfigurationManagerProtocol,
                          &mTableList,
                          &mTableCount
                          ),
    EFI_SUCCESS
    );

  ASSERT_EQ (mTableCount, 5U);

  ValidateSsdtHeader (mTableList[0]);
  ExpectAmlNameInteger (mTableList[0], "\\_SB_.PCI0._SEG", 0);
  ExpectAmlNameInteger (mTableList[0], "\\_SB_.PCI0._PXM", 0);

  ValidateSsdtHeader (mTableList[1]);
  ExpectAmlNameInteger (mTableList[1], "\\_SB_.PCI1._SEG", 1);
  ExpectAmlNameInteger (mTableList[1], "\\_SB_.PCI1._PXM", 1);

  ValidateSsdtHeader (mTableList[2]);
  ExpectAmlNameInteger (mTableList[2], "\\_SB_.PCI2._SEG", 2);
  ExpectAmlNameInteger (mTableList[2], "\\_SB_.PCI2._PXM", 42);

  ValidateSsdtHeader (mTableList[3]);
  ExpectAmlNameInteger (mTableList[3], "\\_SB_.PCI3._SEG", 3);
  ExpectAmlNameInteger (mTableList[3], "\\_SB_.PCI3._PXM", 0x1234);

  ValidateSsdtHeader (mTableList[4]);
  ExpectAmlNameInteger (mTableList[4], "\\_SB_.PCI4._SEG", 4);
  ExpectAmlNameInteger (mTableList[4], "\\_SB_.PCI4._PXM", 0x12345678);
}

TEST_F (SsdtPcieGeneratorTest, GeneratedProximityDomainTest) {
  UINT64  Pxm0;
  UINT64  Pxm1;

  AddProximityDomain (kProximityTokenBase + 0, TRUE, 0);
  AddProximityDomain (kProximityTokenBase + 1, TRUE, 0);

  AddPciSegment (0, kProximityTokenBase + 0);
  AddPciSegment (1, kProximityTokenBase + 1);

  EXPECT_EQ (
    gSsdtPcieGenerator->BuildAcpiTableEx (
                          gSsdtPcieGenerator,
                          &mAcpiTableInfo,
                          gConfigurationManagerProtocol,
                          &mTableList,
                          &mTableCount
                          ),
    EFI_SUCCESS
    );

  ASSERT_EQ (mTableCount, 2U);

  Pxm0 = 0;
  Pxm1 = 0;
  ValidateSsdtHeader (mTableList[0]);
  GetAmlNameInteger (mTableList[0], "\\_SB_.PCI0._PXM", &Pxm0);
  ValidateSsdtHeader (mTableList[1]);
  GetAmlNameInteger (mTableList[1], "\\_SB_.PCI1._PXM", &Pxm1);
  EXPECT_NE (Pxm0, Pxm1);
}

TEST_F (SsdtPcieGeneratorTest, SharedProximityDomainTest) {
  UINT64  Pxm2;
  UINT64  Pxm3;

  AddProximityDomain (kProximityTokenBase + 0, FALSE, 7);
  AddProximityDomain (kProximityTokenBase + 1, TRUE, 0);

  AddPciSegment (0, kProximityTokenBase + 0);
  AddPciSegment (1, kProximityTokenBase + 0);
  AddPciSegment (2, kProximityTokenBase + 1);
  AddPciSegment (3, kProximityTokenBase + 1);

  EXPECT_EQ (
    gSsdtPcieGenerator->BuildAcpiTableEx (
                          gSsdtPcieGenerator,
                          &mAcpiTableInfo,
                          gConfigurationManagerProtocol,
                          &mTableList,
                          &mTableCount
                          ),
    EFI_SUCCESS
    );

  ASSERT_EQ (mTableCount, 4U);

  ValidateSsdtHeader (mTableList[0]);
  ExpectAmlNameInteger (mTableList[0], "\\_SB_.PCI0._PXM", 7);

  ValidateSsdtHeader (mTableList[1]);
  ExpectAmlNameInteger (mTableList[1], "\\_SB_.PCI1._PXM", 7);

  Pxm2 = 0;
  Pxm3 = 0;
  ValidateSsdtHeader (mTableList[2]);
  GetAmlNameInteger (mTableList[2], "\\_SB_.PCI2._PXM", &Pxm2);

  ValidateSsdtHeader (mTableList[3]);
  GetAmlNameInteger (mTableList[3], "\\_SB_.PCI3._PXM", &Pxm3);
  EXPECT_EQ (Pxm2, Pxm3);
}

TEST_F (SsdtPcieGeneratorTest, MixedProximityDomainTest) {
  AddProximityDomain (kProximityTokenBase + 0, FALSE, 3);

  AddPciSegment (0, CM_NULL_TOKEN);
  AddPciSegment (1, kProximityTokenBase + 0);

  EXPECT_EQ (
    gSsdtPcieGenerator->BuildAcpiTableEx (
                          gSsdtPcieGenerator,
                          &mAcpiTableInfo,
                          gConfigurationManagerProtocol,
                          &mTableList,
                          &mTableCount
                          ),
    EFI_SUCCESS
    );

  ASSERT_EQ (mTableCount, 2U);

  ValidateSsdtHeader (mTableList[0]);
  ExpectAmlNodeAbsent (mTableList[0], "\\_SB_.PCI0._PXM");

  ValidateSsdtHeader (mTableList[1]);
  ExpectAmlNameInteger (mTableList[1], "\\_SB_.PCI1._PXM", 3);
}

TEST_F (SsdtPcieGeneratorTest, StandardPcieHostBridgeTest) {
  UINT32  Pnp0a08Id;
  UINT32  Pnp0a03Id;

  ASSERT_EQ (AmlGetEisaIdFromString ("PNP0A08", &Pnp0a08Id), EFI_SUCCESS);
  ASSERT_EQ (AmlGetEisaIdFromString ("PNP0A03", &Pnp0a03Id), EFI_SUCCESS);

  AddPciSegment (0, CM_NULL_TOKEN);

  EXPECT_EQ (
    gSsdtPcieGenerator->BuildAcpiTableEx (
                          gSsdtPcieGenerator,
                          &mAcpiTableInfo,
                          gConfigurationManagerProtocol,
                          &mTableList,
                          &mTableCount
                          ),
    EFI_SUCCESS
    );

  ASSERT_EQ (mTableCount, 1U);
  ValidateSsdtHeader (mTableList[0]);
  ExpectAmlNameInteger (mTableList[0], "\\_SB_.PCI0._UID", 0);
  ExpectAmlNameInteger (mTableList[0], "\\_SB_.PCI0._HID", Pnp0a08Id);
  ExpectAmlNameInteger (mTableList[0], "\\_SB_.PCI0._CID", Pnp0a03Id);
  ExpectAmlNodePresent (mTableList[0], "\\_SB_.PCI0._OSC");
  ExpectAmlNodePresent (mTableList[0], "\\_SB_.PCI0._OSC.SUPP");
  ExpectAmlNodePresent (mTableList[0], "\\_SB_.PCI0._OSC.CTRL");
  ExpectAmlNodeAbsent (mTableList[0], "\\_SB_.PCI0._OSC.SUPC");
  ExpectAmlNodeAbsent (mTableList[0], "\\_SB_.PCI0._OSC.CTRC");
  ExpectAmlNodeAbsent (mTableList[0], "\\_SB_.PCI0._OSC.CMSK");
  ExpectAmlNodeContainsGuid (mTableList[0], "\\_SB_.PCI0._OSC", &kPcieOscUuid);
  ExpectAmlNodeAbsentGuid (mTableList[0], "\\_SB_.PCI0._OSC", &kCxlOscUuid);
}

TEST_F (SsdtPcieGeneratorTest, CxlHostBridgeTest) {
  UINT32  Pnp0a08Id;
  UINT32  Pnp0a03Id;
  UINT64  ExpectedCid[2];

  ASSERT_EQ (AmlGetEisaIdFromString ("PNP0A08", &Pnp0a08Id), EFI_SUCCESS);
  ASSERT_EQ (AmlGetEisaIdFromString ("PNP0A03", &Pnp0a03Id), EFI_SUCCESS);
  ExpectedCid[0] = Pnp0a08Id;
  ExpectedCid[1] = Pnp0a03Id;

  // Use a CXL host bridge UID distinct from both the table index (0) and
  // the PCI segment group number (2) to verify _UID comes from CHBS.
  AddCxlHostBridge (kCxlHostBridgeTokenBase + 0, 0x10);
  AddPciSegment (2, CM_NULL_TOKEN, kCxlHostBridgeTokenBase + 0);

  EXPECT_EQ (
    gSsdtPcieGenerator->BuildAcpiTableEx (
                          gSsdtPcieGenerator,
                          &mAcpiTableInfo,
                          gConfigurationManagerProtocol,
                          &mTableList,
                          &mTableCount
                          ),
    EFI_SUCCESS
    );

  ASSERT_EQ (mTableCount, 1U);
  ValidateSsdtHeader (mTableList[0]);
  ExpectAmlNameInteger (mTableList[0], "\\_SB_.PCI0._UID", 0x10);
  ExpectAmlNameString (mTableList[0], "\\_SB_.PCI0._HID", "ACPI0016");
  ExpectAmlNameIntegerPackage (mTableList[0], "\\_SB_.PCI0._CID", ExpectedCid, 2);
  ExpectAmlNameInteger (mTableList[0], "\\_SB_.PCI0._SEG", 2);
  ExpectAmlNameInteger (mTableList[0], "\\_SB_.PCI0._BBN", 0);
  ExpectAmlNameInteger (mTableList[0], "\\_SB_.PCI0._CCA", 1);
  ExpectAmlNodeAbsent (mTableList[0], "\\_SB_.PCI0._PXM");
  ExpectAmlNodePresent (mTableList[0], "\\_SB_.PCI0._OSC");
  ExpectAmlNodePresent (mTableList[0], "\\_SB_.PCI0._OSC.SUPP");
  ExpectAmlNodePresent (mTableList[0], "\\_SB_.PCI0._OSC.CTRL");
  ExpectAmlNodePresent (mTableList[0], "\\_SB_.PCI0._OSC.SUPC");
  ExpectAmlNodePresent (mTableList[0], "\\_SB_.PCI0._OSC.CTRC");
  ExpectAmlNameInteger (mTableList[0], "\\_SB_.PCI0._OSC.CMSK", 0x01);
  ExpectAmlNodeContainsGuid (mTableList[0], "\\_SB_.PCI0._OSC", &kCxlOscUuid);
  ExpectAmlNodeContainsGuid (mTableList[0], "\\_SB_.PCI0._OSC", &kPcieOscUuid);
}

TEST_F (SsdtPcieGeneratorTest, CxlHostBridgeWithProximityDomainTest) {
  UINT32  Pnp0a08Id;
  UINT32  Pnp0a03Id;
  UINT64  ExpectedCid[2];

  ASSERT_EQ (AmlGetEisaIdFromString ("PNP0A08", &Pnp0a08Id), EFI_SUCCESS);
  ASSERT_EQ (AmlGetEisaIdFromString ("PNP0A03", &Pnp0a03Id), EFI_SUCCESS);
  ExpectedCid[0] = Pnp0a08Id;
  ExpectedCid[1] = Pnp0a03Id;

  AddProximityDomain (kProximityTokenBase + 0, FALSE, 4);
  AddCxlHostBridge (kCxlHostBridgeTokenBase + 0, 5);
  AddPciSegment (1, kProximityTokenBase + 0, kCxlHostBridgeTokenBase + 0);

  EXPECT_EQ (
    gSsdtPcieGenerator->BuildAcpiTableEx (
                          gSsdtPcieGenerator,
                          &mAcpiTableInfo,
                          gConfigurationManagerProtocol,
                          &mTableList,
                          &mTableCount
                          ),
    EFI_SUCCESS
    );

  ASSERT_EQ (mTableCount, 1U);
  ValidateSsdtHeader (mTableList[0]);
  ExpectAmlNameInteger (mTableList[0], "\\_SB_.PCI0._UID", 5);
  ExpectAmlNameString (mTableList[0], "\\_SB_.PCI0._HID", "ACPI0016");
  ExpectAmlNameIntegerPackage (mTableList[0], "\\_SB_.PCI0._CID", ExpectedCid, 2);
  ExpectAmlNameInteger (mTableList[0], "\\_SB_.PCI0._SEG", 1);
  ExpectAmlNameInteger (mTableList[0], "\\_SB_.PCI0._PXM", 4);
  ExpectAmlNodeContainsGuid (mTableList[0], "\\_SB_.PCI0._OSC", &kCxlOscUuid);
  ExpectAmlNodeContainsGuid (mTableList[0], "\\_SB_.PCI0._OSC", &kPcieOscUuid);
}

TEST_F (SsdtPcieGeneratorTest, MixedPcieAndCxlHostBridgesTest) {
  UINT32  Pnp0a08Id;
  UINT32  Pnp0a03Id;
  UINT64  ExpectedCxlCid[2];

  ASSERT_EQ (AmlGetEisaIdFromString ("PNP0A08", &Pnp0a08Id), EFI_SUCCESS);
  ASSERT_EQ (AmlGetEisaIdFromString ("PNP0A03", &Pnp0a03Id), EFI_SUCCESS);
  ExpectedCxlCid[0] = Pnp0a08Id;
  ExpectedCxlCid[1] = Pnp0a03Id;

  AddProximityDomain (kProximityTokenBase + 0, FALSE, 2);
  AddProximityDomain (kProximityTokenBase + 1, FALSE, 3);
  AddCxlHostBridge (kCxlHostBridgeTokenBase + 0, 0x11);
  AddCxlHostBridge (kCxlHostBridgeTokenBase + 1, 0x22);

  AddPciSegment (0, CM_NULL_TOKEN, CM_NULL_TOKEN);
  AddPciSegment (1, CM_NULL_TOKEN, kCxlHostBridgeTokenBase + 0);
  AddPciSegment (2, kProximityTokenBase + 0, CM_NULL_TOKEN);
  AddPciSegment (3, kProximityTokenBase + 1, kCxlHostBridgeTokenBase + 1);

  EXPECT_EQ (
    gSsdtPcieGenerator->BuildAcpiTableEx (
                          gSsdtPcieGenerator,
                          &mAcpiTableInfo,
                          gConfigurationManagerProtocol,
                          &mTableList,
                          &mTableCount
                          ),
    EFI_SUCCESS
    );

  ASSERT_EQ (mTableCount, 4U);

  ValidateSsdtHeader (mTableList[0]);
  ExpectAmlNameInteger (mTableList[0], "\\_SB_.PCI0._UID", 0);
  ExpectAmlNameInteger (mTableList[0], "\\_SB_.PCI0._HID", Pnp0a08Id);
  ExpectAmlNameInteger (mTableList[0], "\\_SB_.PCI0._CID", Pnp0a03Id);
  ExpectAmlNodeAbsent (mTableList[0], "\\_SB_.PCI0._PXM");
  ExpectAmlNodeContainsGuid (mTableList[0], "\\_SB_.PCI0._OSC", &kPcieOscUuid);
  ExpectAmlNodeAbsentGuid (mTableList[0], "\\_SB_.PCI0._OSC", &kCxlOscUuid);

  ValidateSsdtHeader (mTableList[1]);
  ExpectAmlNameInteger (mTableList[1], "\\_SB_.PCI1._UID", 0x11);
  ExpectAmlNameString (mTableList[1], "\\_SB_.PCI1._HID", "ACPI0016");
  ExpectAmlNameIntegerPackage (mTableList[1], "\\_SB_.PCI1._CID", ExpectedCxlCid, 2);
  ExpectAmlNodeAbsent (mTableList[1], "\\_SB_.PCI1._PXM");
  ExpectAmlNodeContainsGuid (mTableList[1], "\\_SB_.PCI1._OSC", &kCxlOscUuid);
  ExpectAmlNodeContainsGuid (mTableList[1], "\\_SB_.PCI1._OSC", &kPcieOscUuid);

  ValidateSsdtHeader (mTableList[2]);
  ExpectAmlNameInteger (mTableList[2], "\\_SB_.PCI2._UID", 2);
  ExpectAmlNameInteger (mTableList[2], "\\_SB_.PCI2._HID", Pnp0a08Id);
  ExpectAmlNameInteger (mTableList[2], "\\_SB_.PCI2._CID", Pnp0a03Id);
  ExpectAmlNameInteger (mTableList[2], "\\_SB_.PCI2._PXM", 2);
  ExpectAmlNodeContainsGuid (mTableList[2], "\\_SB_.PCI2._OSC", &kPcieOscUuid);
  ExpectAmlNodeAbsentGuid (mTableList[2], "\\_SB_.PCI2._OSC", &kCxlOscUuid);

  ValidateSsdtHeader (mTableList[3]);
  ExpectAmlNameInteger (mTableList[3], "\\_SB_.PCI3._UID", 0x22);
  ExpectAmlNameString (mTableList[3], "\\_SB_.PCI3._HID", "ACPI0016");
  ExpectAmlNameIntegerPackage (mTableList[3], "\\_SB_.PCI3._CID", ExpectedCxlCid, 2);
  ExpectAmlNameInteger (mTableList[3], "\\_SB_.PCI3._PXM", 3);
  ExpectAmlNodeContainsGuid (mTableList[3], "\\_SB_.PCI3._OSC", &kCxlOscUuid);
  ExpectAmlNodeContainsGuid (mTableList[3], "\\_SB_.PCI3._OSC", &kPcieOscUuid);
}

TEST_F (SsdtPcieGeneratorTest, DuplicateUidCollisionTest) {
  // Segment 0 is a standard PCIe bridge (_UID = 0); segment 1 is a CXL host
  // bridge whose CHBS also uses UID 0, violating ACPI 6.6 Section 6.1.12.
  AddCxlHostBridge (kCxlHostBridgeTokenBase + 0, 0);
  AddPciSegment (0, CM_NULL_TOKEN, CM_NULL_TOKEN);
  AddPciSegment (1, CM_NULL_TOKEN, kCxlHostBridgeTokenBase + 0);

  EXPECT_EQ (
    gSsdtPcieGenerator->BuildAcpiTableEx (
                          gSsdtPcieGenerator,
                          &mAcpiTableInfo,
                          gConfigurationManagerProtocol,
                          &mTableList,
                          &mTableCount
                          ),
    EFI_INVALID_PARAMETER
    );

  EXPECT_EQ (mTableCount, 0U);
  EXPECT_EQ (mTableList, nullptr);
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
