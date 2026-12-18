/** @file
  GoogleTest AML verification helper library implementation.

  Copyright (c) 2026, Google LLC. All rights reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Library/GoogleTestLib.h>
#include <Library/AmlGoogleTestLib.h>
#include <vector>

extern "C" {
  #include <AmlCoreInterface.h>
  #include <IndustryStandard/AcpiAml.h>
  #include <Library/AmlLib/AmlLib.h>
  #include <Library/BaseMemoryLib.h>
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

struct GuidSearchContext {
  CONST GUID    *TargetGuid;
  BOOLEAN       Found;
};

/**
  Parse an ACPI definition block and locate an AML NameOp node and its value node.

  @param[in]  Table      Pointer to the serialized ACPI DSDT/SSDT table.
  @param[in]  AslPath    Null-terminated ASL path to the AML Name object.
  @param[out] RootNode   Scoped root node holding the parsed AML tree.
  @param[out] ValueNode  Receives the second fixed argument of the NameOp node.
**/
VOID
FindAmlNameValueNode (
  IN  CONST EFI_ACPI_DESCRIPTION_HEADER  *Table,
  IN  CONST CHAR8                        *AslPath,
  OUT       ScopedAmlTree                *RootNode,
  OUT       AML_NODE_HANDLE              *ValueNode
  )
{
  AML_NODE_HANDLE  FoundNode;
  EFI_STATUS       Status;
  UINT8            OpCode;
  UINT8            SubOpCode;

  ASSERT_NE (Table, nullptr);
  ASSERT_NE (AslPath, nullptr);
  ASSERT_NE (RootNode, nullptr);
  ASSERT_NE (ValueNode, nullptr);

  Status = AmlParseDefinitionBlock (Table, RootNode->Receive ());
  ASSERT_EQ (Status, EFI_SUCCESS);
  ASSERT_NE (RootNode->Get (), nullptr);

  FoundNode = nullptr;
  Status    = AmlFindNode (RootNode->Get (), AslPath, &FoundNode);
  ASSERT_EQ (Status, EFI_SUCCESS) << "Expected AML node " << AslPath;
  ASSERT_NE (FoundNode, nullptr);
  ASSERT_EQ (AmlGetNodeType (FoundNode), EAmlNodeObject)
  << "Expected AML object node for " << AslPath;

  OpCode    = 0;
  SubOpCode = 0;
  Status    = AmlGetObjectNodeInfo (FoundNode, &OpCode, &SubOpCode, nullptr, nullptr);
  ASSERT_EQ (Status, EFI_SUCCESS);
  ASSERT_EQ (OpCode, static_cast<UINT8>(AML_NAME_OP))
  << "Expected AML NameOp for " << AslPath;
  ASSERT_EQ (SubOpCode, static_cast<UINT8>(0))
  << "Expected AML NameOp for " << AslPath;

  *ValueNode = AmlGetFixedArgument (FoundNode, EAmlParseIndexTerm1);
  ASSERT_NE (*ValueNode, nullptr)
  << "Expected value node for " << AslPath;
}

/**
  AML tree enumeration callback searching for a raw 16-byte buffer matching a GUID.

  @param[in]      Node     Current AML node being visited.
  @param[in, out] Context  Pointer to a GuidSearchContext structure.
  @param[in, out] Status   Optional status output.

  @retval TRUE   Continue enumeration.
  @retval FALSE  Stop enumeration (GUID found or error encountered).
**/
BOOLEAN
EFIAPI
FindGuidCallback (
  IN      AML_NODE_HANDLE  Node,
  IN  OUT VOID             *Context     OPTIONAL,
  IN  OUT EFI_STATUS       *Status      OPTIONAL
  )
{
  GuidSearchContext    *SearchContext;
  EAML_NODE_DATA_TYPE  DataType;
  EFI_STATUS           LocalStatus;
  UINT8                Buffer[sizeof (GUID)];
  UINT32               BufferSize;

  if ((Node == nullptr) || (Context == nullptr)) {
    if (Status != nullptr) {
      *Status = EFI_INVALID_PARAMETER;
    }

    return FALSE;
  }

  SearchContext = static_cast<GuidSearchContext *>(Context);
  if (AmlGetNodeType (Node) != EAmlNodeData) {
    return TRUE;
  }

  DataType    = EAmlNodeDataTypeNone;
  LocalStatus = AmlGetNodeDataType (Node, &DataType);
  if (EFI_ERROR (LocalStatus)) {
    if (Status != nullptr) {
      *Status = LocalStatus;
    }

    return FALSE;
  }

  if (DataType != EAmlNodeDataTypeRaw) {
    return TRUE;
  }

  BufferSize  = static_cast<UINT32>(sizeof (Buffer));
  LocalStatus = AmlGetDataNodeBuffer (Node, Buffer, &BufferSize);
  if (EFI_ERROR (LocalStatus)) {
    if (Status != nullptr) {
      *Status = LocalStatus;
    }

    return FALSE;
  }

  if ((BufferSize == static_cast<UINT32>(sizeof (GUID))) &&
      (CompareMem (Buffer, SearchContext->TargetGuid, sizeof (GUID)) == 0))
  {
    SearchContext->Found = TRUE;
    return FALSE;
  }

  return TRUE;
}

/**
  Search an AML node subtree for a raw 16-byte buffer matching Guid.

  @param[in]  Table    Pointer to the serialized ACPI DSDT/SSDT table.
  @param[in]  AslPath  Null-terminated ASL path to the AML subtree root.
  @param[in]  Guid     Pointer to the 16-byte GUID to search for.
  @param[out] Found    Receives TRUE if a matching 16-byte raw buffer was found.
**/
VOID
SearchAmlNodeGuid (
  IN  CONST EFI_ACPI_DESCRIPTION_HEADER  *Table,
  IN  CONST CHAR8                        *AslPath,
  IN  CONST GUID                         *Guid,
  OUT       BOOLEAN                      *Found
  )
{
  ScopedAmlTree      RootNode;
  AML_NODE_HANDLE    FoundNode;
  EFI_STATUS         Status;
  EFI_STATUS         EnumStatus;
  GuidSearchContext  Context;

  ASSERT_NE (Table, nullptr);
  ASSERT_NE (AslPath, nullptr);
  ASSERT_NE (Guid, nullptr);
  ASSERT_NE (Found, nullptr);

  *Found = FALSE;

  Status = AmlParseDefinitionBlock (Table, RootNode.Receive ());
  ASSERT_EQ (Status, EFI_SUCCESS);
  ASSERT_NE (RootNode.Get (), nullptr);

  FoundNode = nullptr;
  Status    = AmlFindNode (RootNode.Get (), AslPath, &FoundNode);
  ASSERT_EQ (Status, EFI_SUCCESS) << "Expected AML node " << AslPath;
  ASSERT_NE (FoundNode, nullptr);

  Context.TargetGuid = Guid;
  Context.Found      = FALSE;
  EnumStatus         = EFI_SUCCESS;
  AmlEnumTree (FoundNode, FindGuidCallback, &Context, &EnumStatus);
  ASSERT_EQ (EnumStatus, EFI_SUCCESS);

  *Found = Context.Found;
}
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
  Assert that an AML Name object at the given ASL path has the expected ASCII string value.

  @param[in]  Table          Pointer to the serialized ACPI DSDT/SSDT table.
  @param[in]  AslPath        Null-terminated ASL path to the AML Name object
                             (for example, "\\_SB_.PCI0._HID").
  @param[in]  ExpectedValue  Expected null-terminated ASCII string value.
**/
VOID
EFIAPI
ExpectAmlNameString (
  IN  CONST EFI_ACPI_DESCRIPTION_HEADER  *Table,
  IN  CONST CHAR8                        *AslPath,
  IN  CONST CHAR8                        *ExpectedValue
  )
{
  ScopedAmlTree       RootNode;
  AML_NODE_HANDLE     FoundNode;
  EFI_STATUS          Status;
  UINT32              BufferSize;
  std::vector<CHAR8>  Buffer;

  ASSERT_NE (Table, nullptr);
  ASSERT_NE (AslPath, nullptr);
  ASSERT_NE (ExpectedValue, nullptr);

  Status = AmlParseDefinitionBlock (Table, RootNode.Receive ());
  ASSERT_EQ (Status, EFI_SUCCESS);
  ASSERT_NE (RootNode.Get (), nullptr);

  FoundNode = nullptr;
  Status    = AmlFindNode (RootNode.Get (), AslPath, &FoundNode);
  ASSERT_EQ (Status, EFI_SUCCESS) << "Expected AML node " << AslPath;
  ASSERT_NE (FoundNode, nullptr);

  BufferSize = 0;
  Status     = AmlNameOpGetString (FoundNode, nullptr, &BufferSize);
  ASSERT_EQ (Status, EFI_BUFFER_TOO_SMALL) << "Expected string NameOp for " << AslPath;
  ASSERT_GT (BufferSize, 0U) << "Empty string data buffer for " << AslPath;

  Buffer.resize (BufferSize);
  Status = AmlNameOpGetString (FoundNode, Buffer.data (), &BufferSize);
  ASSERT_EQ (Status, EFI_SUCCESS) << "Failed to read string NameOp for " << AslPath;
  ASSERT_EQ (BufferSize, static_cast<UINT32>(Buffer.size ()));

  EXPECT_STREQ (Buffer.data (), ExpectedValue) << "Mismatch for " << AslPath;
}

/**
  Assert that an AML Name object at the given ASL path holds a Package of integers
  matching ExpectedValues in order.

  @param[in]  Table           Pointer to the serialized ACPI DSDT/SSDT table.
  @param[in]  AslPath         Null-terminated ASL path to the AML Name object
                              (for example, "\\_SB_.PCI0._CID").
  @param[in]  ExpectedValues  Array of expected 64-bit integer package elements.
  @param[in]  ExpectedCount   Number of elements in ExpectedValues.
**/
VOID
EFIAPI
ExpectAmlNameIntegerPackage (
  IN  CONST EFI_ACPI_DESCRIPTION_HEADER  *Table,
  IN  CONST CHAR8                        *AslPath,
  IN  CONST UINT64                       *ExpectedValues,
  IN        UINT32                       ExpectedCount
  )
{
  ScopedAmlTree        RootNode;
  AML_NODE_HANDLE      PackageNode;
  AML_NODE_HANDLE      CountNode;
  AML_NODE_HANDLE      ElementNode;
  EFI_STATUS           Status;
  UINT8                OpCode;
  UINT8                SubOpCode;
  EAML_NODE_DATA_TYPE  DataType;
  UINT8                DeclaredCount;
  UINT32               BufferSize;
  UINT32               Index;
  UINT64               ActualValue;

  if (ExpectedCount > 0) {
    ASSERT_NE (ExpectedValues, nullptr);
  }

  PackageNode = nullptr;
  FindAmlNameValueNode (Table, AslPath, &RootNode, &PackageNode);
  if (::testing::Test::HasFatalFailure ()) {
    return;
  }

  ASSERT_EQ (AmlGetNodeType (PackageNode), EAmlNodeObject)
  << "Expected package object node for " << AslPath;

  OpCode    = 0;
  SubOpCode = 0;
  Status    = AmlGetObjectNodeInfo (PackageNode, &OpCode, &SubOpCode, nullptr, nullptr);
  ASSERT_EQ (Status, EFI_SUCCESS);
  ASSERT_EQ (OpCode, static_cast<UINT8>(AML_PACKAGE_OP))
  << "Expected AML PackageOp for " << AslPath;
  ASSERT_EQ (SubOpCode, static_cast<UINT8>(0))
  << "Expected AML PackageOp for " << AslPath;

  CountNode = AmlGetFixedArgument (PackageNode, EAmlParseIndexTerm0);
  ASSERT_NE (CountNode, nullptr);
  ASSERT_EQ (AmlGetNodeType (CountNode), EAmlNodeData);

  DataType = EAmlNodeDataTypeNone;
  Status   = AmlGetNodeDataType (CountNode, &DataType);
  ASSERT_EQ (Status, EFI_SUCCESS);
  ASSERT_EQ (DataType, EAmlNodeDataTypeUInt);

  DeclaredCount = 0;
  BufferSize    = static_cast<UINT32>(sizeof (DeclaredCount));
  Status        = AmlGetDataNodeBuffer (CountNode, &DeclaredCount, &BufferSize);
  ASSERT_EQ (Status, EFI_SUCCESS);
  ASSERT_EQ (BufferSize, static_cast<UINT32>(sizeof (DeclaredCount)));
  EXPECT_EQ (static_cast<UINT32>(DeclaredCount), ExpectedCount)
  << "Package element count mismatch for " << AslPath;

  Index       = 0;
  ElementNode = AmlGetNextVariableArgument (PackageNode, nullptr);
  while (ElementNode != nullptr) {
    if (Index < ExpectedCount) {
      ActualValue = 0;
      Status      = AmlGetInteger (ElementNode, &ActualValue);
      ASSERT_EQ (Status, EFI_SUCCESS)
      << "Expected integer element at index " << Index << " for " << AslPath;
      EXPECT_EQ (ActualValue, ExpectedValues[Index])
      << "Mismatch at index " << Index << " for " << AslPath;
    }

    Index++;
    ElementNode = AmlGetNextVariableArgument (PackageNode, ElementNode);
  }

  EXPECT_EQ (Index, ExpectedCount)
  << "Package variable argument count mismatch for " << AslPath;
}

/**
  Assert that an AML node exists at the given ASL path.

  @param[in]  Table    Pointer to the serialized ACPI DSDT/SSDT table.
  @param[in]  AslPath  Null-terminated ASL path expected to be present
                       (for example, "\\_SB_.PCI0._OSC").
**/
VOID
EFIAPI
ExpectAmlNodePresent (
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
  EXPECT_EQ (Status, EFI_SUCCESS) << "Expected AML node " << AslPath << " to be present";
  EXPECT_NE (FoundNode, nullptr);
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

/**
  Assert that an AML node subtree at AslPath contains a raw 16-byte buffer
  matching Guid (for example, an ASL ToUUID () buffer inside an _OSC method).

  @param[in]  Table    Pointer to the serialized ACPI DSDT/SSDT table.
  @param[in]  AslPath  Null-terminated ASL path to the AML subtree root
                       (for example, "\\_SB_.PCI0._OSC").
  @param[in]  Guid     Pointer to the expected 16-byte GUID.
**/
VOID
EFIAPI
ExpectAmlNodeContainsGuid (
  IN  CONST EFI_ACPI_DESCRIPTION_HEADER  *Table,
  IN  CONST CHAR8                        *AslPath,
  IN  CONST GUID                         *Guid
  )
{
  BOOLEAN  Found;

  Found = FALSE;
  SearchAmlNodeGuid (Table, AslPath, Guid, &Found);
  if (!::testing::Test::HasFatalFailure ()) {
    EXPECT_TRUE (Found) << "Expected GUID buffer inside " << AslPath;
  }
}

/**
  Assert that an AML node subtree at AslPath does not contain a raw 16-byte
  buffer matching Guid.

  @param[in]  Table    Pointer to the serialized ACPI DSDT/SSDT table.
  @param[in]  AslPath  Null-terminated ASL path to the AML subtree root
                       (for example, "\\_SB_.PCI0._OSC").
  @param[in]  Guid     Pointer to the 16-byte GUID expected to be absent.
**/
VOID
EFIAPI
ExpectAmlNodeAbsentGuid (
  IN  CONST EFI_ACPI_DESCRIPTION_HEADER  *Table,
  IN  CONST CHAR8                        *AslPath,
  IN  CONST GUID                         *Guid
  )
{
  BOOLEAN  Found;

  Found = FALSE;
  SearchAmlNodeGuid (Table, AslPath, Guid, &Found);
  if (!::testing::Test::HasFatalFailure ()) {
    EXPECT_FALSE (Found) << "Expected GUID buffer to be absent from " << AslPath;
  }
}
