/** @file
  Unit tests for the SMBIOS Type 4 Generator: processor speeds.

  Copyright (c) 2026, SiFive, Inc. All rights reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Reference(s):
    - ACPI 6.5 Specification, s8.4.6.1.1 (Continuous Performance Control)
    - DSP0134 SMBIOS 3.8.0, s7.5 (Processor Information)
**/

#include "Base.h"
#include <map>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <Library/GoogleTestLib.h>

extern "C" {
  #include <Uefi.h>
  #include <IndustryStandard/SmBios.h>
  #include <Protocol/ConfigurationManagerProtocol.h>
  #include <Library/BaseMemoryLib.h>
  #include <Library/MemoryAllocationLib.h>
  #include <ConfigurationManagerObject.h>
  #include <ConfigurationManagerHelper.h>
  #include <SmbiosTableGenerator.h>
  #include "GoogleTest/Protocol/MockConfigurationManagerProtocol.h"

  EFI_STATUS
  EFIAPI
  SmbiosType4LibConstructor (
    IN EFI_HANDLE        ImageHandle,
    IN EFI_SYSTEM_TABLE  *SystemTable
    );

  EFI_STATUS
  EFIAPI
  SmbiosType4LibDestructor (
    IN EFI_HANDLE        ImageHandle,
    IN EFI_SYSTEM_TABLE  *SystemTable
    );

  static SMBIOS_TABLE_GENERATOR  *gType4Generator = NULL;

  EFI_STATUS
  EFIAPI
  RegisterSmbiosTableGenerator (
    IN  CONST SMBIOS_TABLE_GENERATOR  *CONST  Generator
    )
  {
    gType4Generator = const_cast<SMBIOS_TABLE_GENERATOR *>(Generator);
    return EFI_SUCCESS;
  }

  EFI_STATUS
  EFIAPI
  DeregisterSmbiosTableGenerator (
    IN  CONST SMBIOS_TABLE_GENERATOR  *CONST  Generator
    )
  {
    gType4Generator = NULL;
    return EFI_SUCCESS;
  }

  // The table factory is not under test: no cache structures.
  SMBIOS_HANDLE
  EFIAPI
  FindSmbiosHandleEx (
    IN  SMBIOS_TABLE_GENERATOR_ID  GeneratorId,
    IN  CM_OBJECT_TOKEN            CmObjToken
    )
  {
    return SMBIOS_HANDLE_INVALID;
  }
}

using namespace testing;

#define TOKEN_PACKAGE  ((CM_OBJECT_TOKEN)0x100)
#define TOKEN_CPU0     ((CM_OBJECT_TOKEN)0x200)
#define TOKEN_CPU1     ((CM_OBJECT_TOKEN)0x201)
#define TOKEN_APIC0    ((CM_OBJECT_TOKEN)0x300)
#define TOKEN_APIC1    ((CM_OBJECT_TOKEN)0x301)
#define TOKEN_CPC0     ((CM_OBJECT_TOKEN)0x400)
#define TOKEN_CPC1     ((CM_OBJECT_TOKEN)0x401)

/// Processor Hierarchy node flags: physical package (bit 0), leaf (bit 3).
#define NODE_PACKAGE  BIT0
#define NODE_LEAF     (BIT3 | BIT1)

/** One socket with two CPUs; each CPU's Local APIC object may reference a
    CPC object. The host build is X64, so the generator reaches the CPC
    through EX64ObjLocalApicX2ApicInfo.
*/
class SmbiosType4GeneratorTest : public ::testing::Test {
protected:
  MockConfigurationManagerProtocol MockConfigMgrProtocol;
  CM_STD_OBJ_SMBIOS_TABLE_INFO SmbiosTableInfo = { 0 };
  CM_ARCH_COMMON_PROC_HIERARCHY_INFO Nodes[3];
  std::map<CM_OBJECT_TOKEN, CM_X64_LOCAL_APIC_X2APIC_INFO> Apics;
  std::map<CM_OBJECT_TOKEN, CM_ARCH_COMMON_CPC_INFO> Cpcs;
  SMBIOS_STRUCTURE **Tables = NULL;
  CM_OBJECT_TOKEN *Tokens   = NULL;
  UINTN TableCount          = 0;

  template <typename T>
  static EFI_STATUS
  ServeOne (
    CM_OBJECT_ID                  Id,
    std::map<CM_OBJECT_TOKEN, T>  &Objects,
    CM_OBJECT_TOKEN               Token,
    CM_OBJ_DESCRIPTOR             *CmObject
    )
  {
    auto  It = Objects.find (Token);

    if (It == Objects.end ()) {
      return EFI_NOT_FOUND;
    }

    *CmObject = CM_OBJ_DESCRIPTOR { Id, sizeof (T), &It->second, 1 };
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
    if ((CmObjectId == CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjProcHierarchyInfo)) &&
        (Token == CM_NULL_TOKEN))
    {
      *CmObject = CM_OBJ_DESCRIPTOR { CmObjectId, sizeof (Nodes), Nodes, ARRAY_SIZE (Nodes) };
      return EFI_SUCCESS;
    }

    if (CmObjectId == CREATE_CM_X64_OBJECT_ID (EX64ObjLocalApicX2ApicInfo)) {
      return ServeOne (CmObjectId, Apics, Token, CmObject);
    }

    if (CmObjectId == CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjCpcInfo)) {
      return ServeOne (CmObjectId, Cpcs, Token, CmObject);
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

    ASSERT_EQ (SmbiosType4LibConstructor (NULL, NULL), EFI_SUCCESS);
    ASSERT_NE (gType4Generator, nullptr);
    SmbiosTableInfo.TableGeneratorId = CREATE_STD_SMBIOS_TABLE_GEN_ID (EStdSmbiosTableIdType04);
    SmbiosTableInfo.TableType        = EFI_SMBIOS_TYPE_PROCESSOR_INFORMATION;

    ZeroMem (Nodes, sizeof (Nodes));
    Nodes[0].Token = TOKEN_PACKAGE;
    Nodes[0].Flags = NODE_PACKAGE;
    for (UINT32 Cpu = 0; Cpu < 2; Cpu++) {
      CM_X64_LOCAL_APIC_X2APIC_INFO  Apic = { 0 };

      Nodes[1 + Cpu].Token             = TOKEN_CPU0 + Cpu;
      Nodes[1 + Cpu].Flags             = NODE_LEAF;
      Nodes[1 + Cpu].ParentToken       = TOKEN_PACKAGE;
      Nodes[1 + Cpu].AcpiIdObjectToken = TOKEN_APIC0 + Cpu;
      Apic.AcpiProcessorUid            = Cpu;
      Apics[TOKEN_APIC0 + Cpu]         = Apic;
    }
  }

  void
  TearDown (
    ) override
  {
    if (Tables != NULL) {
      gType4Generator->FreeTableResourcesEx (gType4Generator, NULL, &SmbiosTableInfo, gConfigurationManagerProtocol, &Tables, &Tokens, TableCount);
    }

    SmbiosType4LibDestructor (NULL, NULL);
  }

  /// Give CPU Cpu a CPC object with integer performance values.
  void
  AddCpc (
    UINT32  Cpu,
    UINT32  Highest,
    UINT32  Nominal,
    UINT32  NominalMhz
    )
  {
    CM_ARCH_COMMON_CPC_INFO  Cpc;

    ZeroMem (&Cpc, sizeof (Cpc));
    Cpc.HighestPerformanceInteger     = Highest;
    Cpc.NominalPerformanceInteger     = Nominal;
    Cpc.NominalFrequencyInteger       = NominalMhz;
    Cpcs[TOKEN_CPC0 + Cpu]            = Cpc;
    Apics[TOKEN_APIC0 + Cpu].CpcToken = TOKEN_CPC0 + Cpu;
  }

  SMBIOS_TABLE_TYPE4 *
  Build (
    )
  {
    EXPECT_EQ (
      gType4Generator->BuildSmbiosTableEx (gType4Generator, NULL, &SmbiosTableInfo, gConfigurationManagerProtocol, &Tables, &Tokens, &TableCount),
      EFI_SUCCESS
      );
    EXPECT_EQ (TableCount, 1U);
    return (TableCount == 1) ? (SMBIOS_TABLE_TYPE4 *)Tables[0] : NULL;
  }
};

/** Max Speed is Highest Performance on the linear map anchored at Nominal
    (ACPI 6.5 s8.4.6.1.1.7); Current Speed is the Nominal Frequency. A
    socket reports its fastest CPU.
*/
TEST_F (SmbiosType4GeneratorTest, SpeedsFromCpc) {
  AddCpc (0, 300, 200, 2000);
  AddCpc (1, 250, 200, 2000);

  SMBIOS_TABLE_TYPE4  *Type4 = Build ();

  ASSERT_NE (Type4, nullptr);
  EXPECT_EQ (Type4->MaxSpeed, 3000);
  EXPECT_EQ (Type4->CurrentSpeed, 2000);
  EXPECT_EQ (Type4->ExternalClock, 0);
}

/// Without CPC information the speeds are unknown (0, SMBIOS s7.5).
TEST_F (SmbiosType4GeneratorTest, NoCpcSpeedsUnknown) {
  SMBIOS_TABLE_TYPE4  *Type4 = Build ();

  ASSERT_NE (Type4, nullptr);
  EXPECT_EQ (Type4->MaxSpeed, 0);
  EXPECT_EQ (Type4->CurrentSpeed, 0);
}

/// Performance given by register (integer 0) cannot be read: speeds unknown.
TEST_F (SmbiosType4GeneratorTest, RegisterCpcSpeedsUnknown) {
  AddCpc (0, 0, 0, 2000);

  SMBIOS_TABLE_TYPE4  *Type4 = Build ();

  ASSERT_NE (Type4, nullptr);
  EXPECT_EQ (Type4->MaxSpeed, 0);
  EXPECT_EQ (Type4->CurrentSpeed, 0);
}

/// A speed above the 16-bit field saturates instead of wrapping.
TEST_F (SmbiosType4GeneratorTest, SpeedSaturates) {
  AddCpc (0, 1000, 10, 2000);

  SMBIOS_TABLE_TYPE4  *Type4 = Build ();

  ASSERT_NE (Type4, nullptr);
  EXPECT_EQ (Type4->MaxSpeed, MAX_UINT16);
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
