/** @file
  GoogleTest AML verification helper library implementation.

  Copyright (c) 2026, Google LLC. All rights reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Library/GoogleTestLib.h>
#include <Library/AmlGoogleTestLib.h>

extern "C" {
  #include <Library/AmlLib/AmlLib.h>
}

namespace {
class ScopedAmlTree {
public:
  ScopedAmlTree (
                 ) = default;

  ~ScopedAmlTree (
                  )
  {
    if (mNode != nullptr) {
      EXPECT_EQ (AmlDeleteTree (mNode), EFI_SUCCESS);
    }
  }

  ScopedAmlTree (
                 const ScopedAmlTree &
                 ) = delete;

  ScopedAmlTree &
  operator= (
    const ScopedAmlTree &
    ) = delete;

  AML_NODE_HANDLE *
  Receive (
    )
  {
    return &mNode;
  }

  AML_NODE_HANDLE
  Get (
    ) const
  {
    return mNode;
  }

private:
  AML_NODE_HANDLE mNode = nullptr;
};
} // namespace

/**
  Retrieve the integer value of an AML Name object at the given ASL path.

  Parses the serialized ACPI definition block, locates the node at AslPath,
  and decodes its integer payload. Asserts via GoogleTest if the table cannot
  be parsed, the node is not found, or the node is not an integer Name object.

  @param[in]  Table    Pointer to the serialized ACPI DSDT/SSDT table.
  @param[in]  AslPath  Null-terminated ASL path to the AML Name object
                       (for example, "\\_SB_.PCI0._PXM").
  @param[out] Value    On success, receives the decoded 64-bit integer value.
**/
VOID
EFIAPI
GetAmlNameInteger (
  IN  CONST EFI_ACPI_DESCRIPTION_HEADER  *Table,
  IN  CONST CHAR8                        *AslPath,
  OUT       UINT64                       *Value
  )
{
  ScopedAmlTree    RootNode;
  AML_NODE_HANDLE  FoundNode;
  EFI_STATUS       Status;

  ASSERT_NE (Table, nullptr);
  ASSERT_NE (AslPath, nullptr);
  ASSERT_NE (Value, nullptr);

  Status = AmlParseDefinitionBlock (Table, RootNode.Receive ());
  ASSERT_EQ (Status, EFI_SUCCESS);
  ASSERT_NE (RootNode.Get (), nullptr);

  FoundNode = nullptr;
  Status    = AmlFindNode (RootNode.Get (), AslPath, &FoundNode);
  ASSERT_EQ (Status, EFI_SUCCESS) << "Expected AML node " << AslPath;
  ASSERT_NE (FoundNode, nullptr);

  Status = AmlNameOpGetInteger (FoundNode, Value);
  ASSERT_EQ (Status, EFI_SUCCESS) << "Expected integer NameOp for " << AslPath;
}

/**
  Assert that an AML Name object at the given ASL path has the expected integer value.

  @param[in]  Table          Pointer to the serialized ACPI DSDT/SSDT table.
  @param[in]  AslPath        Null-terminated ASL path to the AML Name object
                             (for example, "\\_SB_.PCI0._PXM").
  @param[in]  ExpectedValue  Expected integer value of the named AML object.
**/
VOID
EFIAPI
ExpectAmlNameInteger (
  IN  CONST EFI_ACPI_DESCRIPTION_HEADER  *Table,
  IN  CONST CHAR8                        *AslPath,
  IN        UINT64                       ExpectedValue
  )
{
  UINT64  ActualValue;

  ActualValue = 0;
  GetAmlNameInteger (Table, AslPath, &ActualValue);
  if (!::testing::Test::HasFatalFailure ()) {
    EXPECT_EQ (ActualValue, ExpectedValue) << "Mismatch for " << AslPath;
  }
}

/**
  Assert that no AML node exists at the given ASL path.

  @param[in]  Table    Pointer to the serialized ACPI DSDT/SSDT table.
  @param[in]  AslPath  Null-terminated ASL path expected to be absent
                       (for example, "\\_SB_.PCI0._PXM").
**/
VOID
EFIAPI
ExpectAmlNodeAbsent (
  IN  CONST EFI_ACPI_DESCRIPTION_HEADER  *Table,
  IN  CONST CHAR8                        *AslPath
  )
{
  ScopedAmlTree    RootNode;
  AML_NODE_HANDLE  FoundNode;
  EFI_STATUS       Status;

  ASSERT_NE (Table, nullptr);
  ASSERT_NE (AslPath, nullptr);

  Status = AmlParseDefinitionBlock (Table, RootNode.Receive ());
  ASSERT_EQ (Status, EFI_SUCCESS);
  ASSERT_NE (RootNode.Get (), nullptr);

  FoundNode = nullptr;
  Status    = AmlFindNode (RootNode.Get (), AslPath, &FoundNode);
  EXPECT_EQ (Status, EFI_NOT_FOUND) << "Expected AML node " << AslPath << " to be absent";
  EXPECT_EQ (FoundNode, nullptr);
}
