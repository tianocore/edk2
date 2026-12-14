/** @file
  Regression tests for X.509 signature-list enrollment checks.

  Copyright (c) Microsoft Corporation.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <GoogleTest/Library/MockBaseCryptLib.h>

extern "C" {
  #include "../AuthServiceInternal.h"
  #include <Library/VariablePolicyLib.h>

  BOOLEAN
  EFIAPI
  UserPhysicalPresent (
    VOID
    )
  {
    return FALSE;
  }

  BOOLEAN
  EFIAPI
  IsVariablePolicyEnabled (
    VOID
    )
  {
    return TRUE;
  }
}

class X509EnrollmentTest : public testing::Test {
protected:
  testing::StrictMock<MockBaseCryptLib> Crypto;
  static AUTH_VARIABLE_INFO WrittenVariable;
  static UINTN UpdateCount;
  AUTH_VAR_LIB_CONTEXT_IN Context;
  UINT8 Data[OFFSET_OF_AUTHINFO2_CERT_DATA + sizeof (EFI_SIGNATURE_LIST) + sizeof (EFI_GUID) + 1];
  EFI_SIGNATURE_LIST *SignatureList;
  static constexpr UINT32 Attributes = EFI_VARIABLE_NON_VOLATILE |
                                       EFI_VARIABLE_BOOTSERVICE_ACCESS |
                                       EFI_VARIABLE_RUNTIME_ACCESS |
                                       EFI_VARIABLE_TIME_BASED_AUTHENTICATED_WRITE_ACCESS;

  static EFI_STATUS EFIAPI
  FindVariable (
    CHAR16              *VariableName,
    EFI_GUID            *VendorGuid,
    AUTH_VARIABLE_INFO  *VariableInfo
    )
  {
    return EFI_NOT_FOUND;
  }

  static EFI_STATUS EFIAPI
  UpdateVariable (
    AUTH_VARIABLE_INFO  *VariableInfo
    )
  {
    WrittenVariable = *VariableInfo;
    UpdateCount++;
    return EFI_SUCCESS;
  }

  void
  SetUp (
    ) override
  {
    EFI_VARIABLE_AUTHENTICATION_2  *Auth;

    ZeroMem (&Context, sizeof (Context));
    Context.FindVariable   = FindVariable;
    Context.UpdateVariable = UpdateVariable;
    mAuthVarLibContextIn   = &Context;
    mPlatformMode          = SETUP_MODE;
    UpdateCount            = 0;
    ZeroMem (&WrittenVariable, sizeof (WrittenVariable));
    ZeroMem (Data, sizeof (Data));

    Auth                                = (EFI_VARIABLE_AUTHENTICATION_2 *)Data;
    Auth->TimeStamp.Year                = 2026;
    Auth->TimeStamp.Month               = 1;
    Auth->TimeStamp.Day                 = 1;
    Auth->AuthInfo.Hdr.dwLength         = OFFSET_OF (WIN_CERTIFICATE_UEFI_GUID, CertData);
    Auth->AuthInfo.Hdr.wRevision        = 0x0200;
    Auth->AuthInfo.Hdr.wCertificateType = WIN_CERT_TYPE_EFI_GUID;
    Auth->AuthInfo.CertType             = gEfiCertPkcs7Guid;
    SignatureList                       = (EFI_SIGNATURE_LIST *)(Data + OFFSET_OF_AUTHINFO2_CERT_DATA);
    SignatureList->SignatureType        = gEfiCertX509Guid;
    SignatureList->SignatureListSize    = sizeof (EFI_SIGNATURE_LIST);
    SignatureList->SignatureSize        = sizeof (EFI_GUID);
  }

  void
  TearDown (
    ) override
  {
    mAuthVarLibContextIn = NULL;
  }

  VOID
  AddCertificate (
    )
  {
    SignatureList->SignatureListSize += sizeof (EFI_GUID) + 1;
    SignatureList->SignatureSize++;
  }

  EFI_STATUS
  Write (
    )
  {
    return AuthVariableLibProcessVariable (
             (CHAR16 *)EFI_IMAGE_SECURITY_DATABASE1,
             &gEfiImageSecurityDatabaseGuid,
             Data,
             OFFSET_OF_AUTHINFO2_CERT_DATA + SignatureList->SignatureListSize,
             Attributes
             );
  }
};

AUTH_VARIABLE_INFO  X509EnrollmentTest::WrittenVariable;
UINTN               X509EnrollmentTest::UpdateCount;

TEST_F (X509EnrollmentTest, EmptyX509ListDoesNotQueryPublicKeySupport) {
  EXPECT_CALL (Crypto, X509IsPublicKeySupported (testing::_, testing::_)).Times (0);

  ASSERT_EQ (Write (), EFI_SUCCESS);
  ASSERT_EQ (UpdateCount, 1u);
  EXPECT_EQ (WrittenVariable.Data, SignatureList);
  EXPECT_EQ (WrittenVariable.DataSize, sizeof (EFI_SIGNATURE_LIST));
  EXPECT_EQ (WrittenVariable.Attributes, Attributes);
}

TEST_F (X509EnrollmentTest, NonemptyX509ListRequiresSupportedPublicKey) {
  AddCertificate ();
  EXPECT_CALL (
    Crypto,
    X509IsPublicKeySupported (Data + OFFSET_OF_AUTHINFO2_CERT_DATA + sizeof (EFI_SIGNATURE_LIST) + sizeof (EFI_GUID), 1)
    )
    .WillOnce (testing::Return (TRUE));

  ASSERT_EQ (Write (), EFI_SUCCESS);
  EXPECT_EQ (UpdateCount, 1u);
  EXPECT_EQ (WrittenVariable.DataSize, sizeof (EFI_SIGNATURE_LIST) + sizeof (EFI_GUID) + 1);
}

TEST_F (X509EnrollmentTest, NonemptyX509ListWithUnsupportedPublicKeyIsNotStored) {
  AddCertificate ();
  EXPECT_CALL (
    Crypto,
    X509IsPublicKeySupported (Data + OFFSET_OF_AUTHINFO2_CERT_DATA + sizeof (EFI_SIGNATURE_LIST) + sizeof (EFI_GUID), 1)
    )
    .Times (testing::AtLeast (1))
    .WillRepeatedly (testing::Return (FALSE));

  EXPECT_EQ (Write (), EFI_INVALID_PARAMETER);
  EXPECT_EQ (UpdateCount, 0u);
}

int
main (
  int   Argc,
  char  *Argv[]
  )
{
  testing::InitGoogleTest (&Argc, Argv);
  return RUN_ALL_TESTS ();
}
