/** @file
  RIMT Table Generator

  Copyright (c) Microsoft Corporation.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Reference(s):
    - RISC-V IO Mapping Table (RIMT) Specification, Version v1.0
      (https://github.com/riscv-non-isa/riscv-acpi-rimt/releases/download/v1.0/rimt-spec.pdf)

  @par Glossary:
    - Cm or CM   - Configuration Manager
    - Obj or OBJ - Object
**/

#include <IndustryStandard/RiscVIoMappingTable.h>
#include <Library/AcpiLib.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Protocol/AcpiTable.h>

// Module specific include files.
#include <AcpiTableGenerator.h>
#include <ConfigurationManagerObject.h>
#include <ConfigurationManagerHelper.h>
#include <Library/TableHelperLib.h>
#include <Protocol/ConfigurationManagerProtocol.h>

/** RISC-V RIMT Generator

Requirements:
  The following Configuration Manager Object(s) are used by this Generator:
  - ERiscVObjRimtIommuInfo (at least one)
  - ERiscVObjRimtInterruptWireInfo (referenced by an IOMMU's InterruptWireToken)
  - ERiscVObjRimtPcieRcInfo
  - ERiscVObjRimtPlatformDeviceInfo
  - ERiscVObjRimtIdMappingInfo (referenced by IdMappingToken)
  At least one PCIe root complex or platform device node is required: the
  spec (section 2.1) asks for the IOMMU plus the devices behind it.
*/

GET_OBJECT_LIST (
  EObjNameSpaceRiscV,
  ERiscVObjRimtIommuInfo,
  CM_RISCV_RIMT_IOMMU_INFO
  );

GET_OBJECT_LIST (
  EObjNameSpaceRiscV,
  ERiscVObjRimtInterruptWireInfo,
  CM_RISCV_RIMT_INTERRUPT_WIRE_INFO
  );

GET_OBJECT_LIST (
  EObjNameSpaceRiscV,
  ERiscVObjRimtPcieRcInfo,
  CM_RISCV_RIMT_PCIE_RC_INFO
  );

GET_OBJECT_LIST (
  EObjNameSpaceRiscV,
  ERiscVObjRimtPlatformDeviceInfo,
  CM_RISCV_RIMT_PLATFORM_DEVICE_INFO
  );

GET_OBJECT_LIST (
  EObjNameSpaceRiscV,
  ERiscVObjRimtIdMappingInfo,
  CM_RISCV_RIMT_ID_MAPPING_INFO
  );

/// Reserved bits of the IOMMU node Flags (RIMT Table 3): bits [31:2].
#define RIMT_IOMMU_FLAGS_RESERVED  (~(UINT32)0x3)

/// Reserved bits of the Interrupt Wire Flags (RIMT Table 4): bits [31:2].
#define RIMT_WIRE_FLAGS_RESERVED  (~(UINT32)0x3)

/// Reserved bits of the PCIe RC node and ID mapping Flags (Tables 5, 6).
#define RIMT_ATS_PRI_FLAGS_RESERVED  (~(UINT32)0x3)

/// IOMMU node Flags bit 0: the IOMMU is a PCIe device.
#define RIMT_IOMMU_FLAG_PCIE  BIT0

/** Size of an IOMMU node with its interrupt wire array (RIMT Tables 3, 4).

  @param [in] Iommu  The IOMMU object.

  @return The node size in bytes.
**/
STATIC
UINT32
IommuNodeSize (
  IN CONST CM_RISCV_RIMT_IOMMU_INFO  *Iommu
  )
{
  return sizeof (EFI_ACPI_6_6_RIMT_IOMMU_NODE_STRUCTURE) +
         Iommu->InterruptWireCount *
         sizeof (EFI_ACPI_6_6_RIMT_INTERRUPT_WIRE_STRUCTURE);
}

/** Size of a PCIe root complex node with its ID mappings (RIMT Tables 5, 6).

  @param [in] Rc  The root complex object.

  @return The node size in bytes.
**/
STATIC
UINT32
PcieRcNodeSize (
  IN CONST CM_RISCV_RIMT_PCIE_RC_INFO  *Rc
  )
{
  return sizeof (EFI_ACPI_6_6_RIMT_PCIE_ROOT_COMPLEX_NODE_STRUCTURE) +
         Rc->IdMappingCount * sizeof (EFI_ACPI_6_6_RIMT_ID_MAPPING_STRUCTURE);
}

/** Offset of the ID mapping array in a platform device node: the device
    object name, NULL terminated, padded with zeros to a 4-byte boundary
    (RIMT Table 7).

  @param [in] Dev  The platform device object.

  @return The offset from the start of the node.
**/
STATIC
UINT32
PlatformDeviceIdMapOffset (
  IN CONST CM_RISCV_RIMT_PLATFORM_DEVICE_INFO  *Dev
  )
{
  UINT32  NameSize;

  NameSize = (UINT32)AsciiStrSize (Dev->DeviceObjectName);
  return ALIGN_VALUE (
           sizeof (EFI_ACPI_6_6_RIMT_PLATFORM_DEVICE_NODE_STRUCTURE) + NameSize,
           4
           );
}

/** Size of a platform device node with its ID mappings (RIMT Table 7).

  @param [in] Dev  The platform device object.

  @return The node size in bytes.
**/
STATIC
UINT32
PlatformDeviceNodeSize (
  IN CONST CM_RISCV_RIMT_PLATFORM_DEVICE_INFO  *Dev
  )
{
  return PlatformDeviceIdMapOffset (Dev) +
         Dev->IdMappingCount * sizeof (EFI_ACPI_6_6_RIMT_ID_MAPPING_STRUCTURE);
}

/** Find the table offset of the IOMMU node a token names.

  @param [in]  IommuList     The IOMMU objects.
  @param [in]  IommuOffsets  Their node offsets in the table.
  @param [in]  IommuCount    Number of IOMMU objects.
  @param [in]  Token         The IOMMU token.
  @param [out] Offset        The node offset.

  @retval EFI_SUCCESS    Found.
  @retval EFI_NOT_FOUND  No IOMMU carries that token.
**/
STATIC
EFI_STATUS
FindIommuOffset (
  IN  CONST CM_RISCV_RIMT_IOMMU_INFO  *IommuList,
  IN  CONST UINT32                    *IommuOffsets,
  IN  UINT32                          IommuCount,
  IN  CM_OBJECT_TOKEN                 Token,
  OUT UINT32                          *Offset
  )
{
  UINT32  Index;

  if (Token == CM_NULL_TOKEN) {
    return EFI_NOT_FOUND;
  }

  for (Index = 0; Index < IommuCount; Index++) {
    if (IommuList[Index].Token == Token) {
      *Offset = IommuOffsets[Index];
      return EFI_SUCCESS;
    }
  }

  return EFI_NOT_FOUND;
}

/** Write an ID mapping array (RIMT Table 6).

  KEY: NumIds is a count (Table 6: "Number of IDs in the range"), not the
  count minus one IORT uses; within one node no two ranges may overlap
  (section 2.1.2: "A range of source IDs must map to a single IOMMU only").

  @param [in]  CfgMgrProtocol  The Configuration Manager protocol.
  @param [in]  Token           Token of the CM_RISCV_RIMT_ID_MAPPING_INFO array.
  @param [in]  Count           Expected number of mappings.
  @param [in]  IommuList       The IOMMU objects.
  @param [in]  IommuOffsets    Their node offsets in the table.
  @param [in]  IommuCount      Number of IOMMU objects.
  @param [out] Map             Where to write the array.

  @retval EFI_SUCCESS            Written.
  @retval EFI_INVALID_PARAMETER  A mapping is invalid.
  @retval EFI_NOT_FOUND          A referenced object is missing.
**/
STATIC
EFI_STATUS
AddIdMappings (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  CfgMgrProtocol,
  IN        CM_OBJECT_TOKEN                               Token,
  IN        UINT32                                        Count,
  IN  CONST CM_RISCV_RIMT_IOMMU_INFO                      *IommuList,
  IN  CONST UINT32                                        *IommuOffsets,
  IN        UINT32                                        IommuCount,
  OUT       EFI_ACPI_6_6_RIMT_ID_MAPPING_STRUCTURE        *Map
  )
{
  EFI_STATUS                     Status;
  CM_RISCV_RIMT_ID_MAPPING_INFO  *MapList;
  UINT32                         MapCount;
  UINT32                         Index;
  UINT32                         Other;
  UINT32                         Offset;
  UINT64                         EndA;
  UINT64                         EndB;

  if (Count == 0) {
    return EFI_SUCCESS;
  }

  Status = GetERiscVObjRimtIdMappingInfo (CfgMgrProtocol, Token, &MapList, &MapCount);
  if (EFI_ERROR (Status) || (MapCount != Count)) {
    DEBUG ((
      DEBUG_ERROR,
      "ERROR: RIMT: ID mappings for token %p: %r, %d of %d\n",
      Token,
      Status,
      MapCount,
      Count
      ));
    return EFI_ERROR (Status) ? Status : EFI_INVALID_PARAMETER;
  }

  for (Index = 0; Index < MapCount; Index++) {
    if ((MapList[Index].NumIds == 0) ||
        ((MapList[Index].Flags & RIMT_ATS_PRI_FLAGS_RESERVED) != 0))
    {
      DEBUG ((DEBUG_ERROR, "ERROR: RIMT: ID mapping %d: empty range or reserved flags\n", Index));
      return EFI_INVALID_PARAMETER;
    }

    EndA = (UINT64)MapList[Index].SourceIdBase + MapList[Index].NumIds;
    for (Other = 0; Other < Index; Other++) {
      EndB = (UINT64)MapList[Other].SourceIdBase + MapList[Other].NumIds;
      if ((MapList[Index].SourceIdBase < EndB) && (MapList[Other].SourceIdBase < EndA)) {
        DEBUG ((DEBUG_ERROR, "ERROR: RIMT: ID mappings %d and %d overlap\n", Other, Index));
        return EFI_INVALID_PARAMETER;
      }
    }

    Status = FindIommuOffset (
               IommuList,
               IommuOffsets,
               IommuCount,
               MapList[Index].IommuToken,
               &Offset
               );
    if (EFI_ERROR (Status)) {
      DEBUG ((DEBUG_ERROR, "ERROR: RIMT: ID mapping %d names no IOMMU (token %p)\n", Index, MapList[Index].IommuToken));
      return Status;
    }

    Map[Index].SourceIdBase            = MapList[Index].SourceIdBase;
    Map[Index].NumberOfIDs             = MapList[Index].NumIds;
    Map[Index].DestinationDeviceIdBase = MapList[Index].DestinationDeviceIdBase;
    Map[Index].DestinationIommuOffset  = Offset;
    Map[Index].Flags                   = MapList[Index].Flags;
  }

  return EFI_SUCCESS;
}

/** Construct the RIMT.

  The nodes are laid out IOMMUs first, then PCIe root complexes, then
  platform devices; a node's ID is its index in that array (Tables 3, 5, 7:
  "It can be simply the array index in the RIMT node array").

  @param [in]  This            Pointer to the table generator.
  @param [in]  AcpiTableInfo   Pointer to the ACPI Table Info.
  @param [in]  CfgMgrProtocol  Pointer to the Configuration Manager
                               Protocol Interface.
  @param [out] Table           Pointer to the constructed ACPI Table.

  @retval EFI_SUCCESS            Table generated successfully.
  @retval EFI_INVALID_PARAMETER  A parameter or a CM object is invalid.
  @retval EFI_NOT_FOUND          A required object was not found.
  @retval EFI_OUT_OF_RESOURCES   Memory allocation failed.
**/
STATIC
EFI_STATUS
EFIAPI
BuildRimtTable (
  IN  CONST ACPI_TABLE_GENERATOR                  *CONST  This,
  IN  CONST CM_STD_OBJ_ACPI_TABLE_INFO            *CONST  AcpiTableInfo,
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  CfgMgrProtocol,
  OUT       EFI_ACPI_DESCRIPTION_HEADER          **CONST  Table
  )
{
  EFI_STATUS                                          Status;
  CM_RISCV_RIMT_IOMMU_INFO                            *IommuList;
  UINT32                                              IommuCount;
  CM_RISCV_RIMT_PCIE_RC_INFO                          *RcList;
  UINT32                                              RcCount;
  CM_RISCV_RIMT_PLATFORM_DEVICE_INFO                  *DevList;
  UINT32                                              DevCount;
  CM_RISCV_RIMT_INTERRUPT_WIRE_INFO                   *WireList;
  UINT32                                              WireCount;
  UINT32                                              *IommuOffsets;
  UINT64                                              TableSize;
  UINT32                                              NodeSize;
  UINT32                                              Offset;
  UINT32                                              Index;
  UINT32                                              Wire;
  UINT16                                              NodeId;
  UINT8                                               *Base;
  EFI_ACPI_6_6_RIMT_STRUCTURE                         *Rimt;
  EFI_ACPI_6_6_RIMT_IOMMU_NODE_STRUCTURE              *IommuNode;
  EFI_ACPI_6_6_RIMT_INTERRUPT_WIRE_STRUCTURE          *WireNode;
  EFI_ACPI_6_6_RIMT_PCIE_ROOT_COMPLEX_NODE_STRUCTURE  *RcNode;
  EFI_ACPI_6_6_RIMT_PLATFORM_DEVICE_NODE_STRUCTURE    *DevNode;

  ASSERT (This != NULL);
  ASSERT (AcpiTableInfo != NULL);
  ASSERT (CfgMgrProtocol != NULL);
  ASSERT (Table != NULL);
  ASSERT (AcpiTableInfo->TableGeneratorId == This->GeneratorID);
  ASSERT (AcpiTableInfo->AcpiTableSignature == This->AcpiTableSignature);

  *Table       = NULL;
  IommuOffsets = NULL;
  IommuList    = NULL;
  RcList       = NULL;
  DevList      = NULL;
  IommuCount   = 0;
  RcCount      = 0;
  DevCount     = 0;

  if ((AcpiTableInfo->AcpiTableRevision < This->MinAcpiTableRevision) ||
      (AcpiTableInfo->AcpiTableRevision > This->AcpiTableRevision))
  {
    DEBUG ((DEBUG_ERROR, "ERROR: RIMT: Requested table revision = %d is not supported.\n", AcpiTableInfo->AcpiTableRevision));
    return EFI_INVALID_PARAMETER;
  }

  Status = GetERiscVObjRimtIommuInfo (CfgMgrProtocol, CM_NULL_TOKEN, &IommuList, &IommuCount);
  if (EFI_ERROR (Status) || (IommuCount == 0)) {
    DEBUG ((DEBUG_ERROR, "ERROR: RIMT: No IOMMU objects: %r\n", Status));
    return EFI_NOT_FOUND;
  }

  Status = GetERiscVObjRimtPcieRcInfo (CfgMgrProtocol, CM_NULL_TOKEN, &RcList, &RcCount);
  if (EFI_ERROR (Status) && (Status != EFI_NOT_FOUND)) {
    return Status;
  }

  Status = GetERiscVObjRimtPlatformDeviceInfo (CfgMgrProtocol, CM_NULL_TOKEN, &DevList, &DevCount);
  if (EFI_ERROR (Status) && (Status != EFI_NOT_FOUND)) {
    return Status;
  }

  if ((RcCount + DevCount) == 0) {
    DEBUG ((DEBUG_ERROR, "ERROR: RIMT: No device behind the IOMMU (section 2.1 wants at least two nodes)\n"));
    return EFI_NOT_FOUND;
  }

  IommuOffsets = AllocateZeroPool (IommuCount * sizeof (UINT32));
  if (IommuOffsets == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  // Sizes, and the IOMMU node offsets the ID mappings refer to.
  TableSize = sizeof (EFI_ACPI_6_6_RIMT_STRUCTURE);
  for (Index = 0; Index < IommuCount; Index++) {
    if ((IommuList[Index].Flags & RIMT_IOMMU_FLAGS_RESERVED) != 0) {
      DEBUG ((DEBUG_ERROR, "ERROR: RIMT: IOMMU %d: reserved flags 0x%x\n", Index, IommuList[Index].Flags));
      Status = EFI_INVALID_PARAMETER;
      goto error_handler;
    }

    IommuOffsets[Index] = (UINT32)TableSize;
    TableSize          += IommuNodeSize (&IommuList[Index]);
  }

  for (Index = 0; Index < RcCount; Index++) {
    TableSize += PcieRcNodeSize (&RcList[Index]);
  }

  for (Index = 0; Index < DevCount; Index++) {
    if (DevList[Index].DeviceObjectName == NULL) {
      Status = EFI_INVALID_PARAMETER;
      goto error_handler;
    }

    TableSize += PlatformDeviceNodeSize (&DevList[Index]);
  }

  if (TableSize > MAX_UINT32) {
    Status = EFI_INVALID_PARAMETER;
    goto error_handler;
  }

  *Table = AllocateZeroPool ((UINTN)TableSize);
  if (*Table == NULL) {
    Status = EFI_OUT_OF_RESOURCES;
    goto error_handler;
  }

  Base   = (UINT8 *)*Table;
  Rimt   = (EFI_ACPI_6_6_RIMT_STRUCTURE *)*Table;
  Status = AddAcpiHeader (CfgMgrProtocol, This, &Rimt->Header, AcpiTableInfo, (UINT32)TableSize);
  if (EFI_ERROR (Status)) {
    goto error_handler;
  }

  Rimt->NumberOfRimtNodes     = IommuCount + RcCount + DevCount;
  Rimt->OffsetToRimtNodeArray = sizeof (EFI_ACPI_6_6_RIMT_STRUCTURE);
  Rimt->Reserved              = 0;

  NodeId = 0;
  Offset = sizeof (EFI_ACPI_6_6_RIMT_STRUCTURE);

  for (Index = 0; Index < IommuCount; Index++, NodeId++) {
    NodeSize = IommuNodeSize (&IommuList[Index]);
    if (NodeSize > MAX_UINT16) {
      Status = EFI_INVALID_PARAMETER;
      goto error_handler;
    }

    IommuNode                  = (EFI_ACPI_6_6_RIMT_IOMMU_NODE_STRUCTURE *)(Base + Offset);
    IommuNode->Header.Type     = RimtNodeIommu;
    IommuNode->Header.Revision = EFI_ACPI_6_6_RIMT_IOMMU_NODE_STRUCTURE_VERSION;
    IommuNode->Header.Length   = (UINT16)NodeSize;
    IommuNode->Header.Id       = NodeId;
    CopyMem (&IommuNode->HardwareId, IommuList[Index].HardwareId, RISCV_HWID_LENGTH);
    IommuNode->BaseAddress            = IommuList[Index].BaseAddress;
    IommuNode->Flags                  = IommuList[Index].Flags;
    IommuNode->ProximityDomain        = IommuList[Index].ProximityDomain;
    IommuNode->PcieSegmentNumber      = IommuList[Index].PcieSegmentNumber;
    IommuNode->PcieBdf                = IommuList[Index].PcieBdf;
    IommuNode->NumberOfInterruptWires = (UINT16)IommuList[Index].InterruptWireCount;
    // NOTE: Table 3 makes the offset valid only with wires; it is written
    // either way, as the start of the (possibly empty) array.
    IommuNode->InterruptWireArrayOffset = sizeof (EFI_ACPI_6_6_RIMT_IOMMU_NODE_STRUCTURE);

    if (IommuList[Index].InterruptWireCount > 0) {
      Status = GetERiscVObjRimtInterruptWireInfo (
                 CfgMgrProtocol,
                 IommuList[Index].InterruptWireToken,
                 &WireList,
                 &WireCount
                 );
      if (EFI_ERROR (Status) || (WireCount != IommuList[Index].InterruptWireCount)) {
        DEBUG ((DEBUG_ERROR, "ERROR: RIMT: IOMMU %d interrupt wires: %r\n", Index, Status));
        Status = EFI_ERROR (Status) ? Status : EFI_INVALID_PARAMETER;
        goto error_handler;
      }

      WireNode = (EFI_ACPI_6_6_RIMT_INTERRUPT_WIRE_STRUCTURE *)((UINT8 *)IommuNode + IommuNode->InterruptWireArrayOffset);
      for (Wire = 0; Wire < WireCount; Wire++) {
        if ((WireList[Wire].Flags & RIMT_WIRE_FLAGS_RESERVED) != 0) {
          Status = EFI_INVALID_PARAMETER;
          goto error_handler;
        }

        WireNode[Wire].InterruptNumber = WireList[Wire].InterruptNumber;
        WireNode[Wire].Flags           = WireList[Wire].Flags;
      }
    }

    Offset += NodeSize;
  }

  for (Index = 0; Index < RcCount; Index++, NodeId++) {
    NodeSize = PcieRcNodeSize (&RcList[Index]);
    if ((NodeSize > MAX_UINT16) ||
        ((RcList[Index].Flags & RIMT_ATS_PRI_FLAGS_RESERVED) != 0))
    {
      Status = EFI_INVALID_PARAMETER;
      goto error_handler;
    }

    RcNode                       = (EFI_ACPI_6_6_RIMT_PCIE_ROOT_COMPLEX_NODE_STRUCTURE *)(Base + Offset);
    RcNode->Header.Type          = RimtNodePcieRc;
    RcNode->Header.Revision      = EFI_ACPI_6_6_RIMT_PCIE_ROOT_COMPLEX_NODE_STRUCTURE_VERSION;
    RcNode->Header.Length        = (UINT16)NodeSize;
    RcNode->Header.Id            = NodeId;
    RcNode->Flags                = RcList[Index].Flags;
    RcNode->PcieSegmentNumber    = RcList[Index].PcieSegmentNumber;
    RcNode->IdMappingArrayOffset = sizeof (EFI_ACPI_6_6_RIMT_PCIE_ROOT_COMPLEX_NODE_STRUCTURE);
    RcNode->NumberOfIdMappings   = (UINT16)RcList[Index].IdMappingCount;
    Status                       = AddIdMappings (
                                     CfgMgrProtocol,
                                     RcList[Index].IdMappingToken,
                                     RcList[Index].IdMappingCount,
                                     IommuList,
                                     IommuOffsets,
                                     IommuCount,
                                     (EFI_ACPI_6_6_RIMT_ID_MAPPING_STRUCTURE *)((UINT8 *)RcNode + RcNode->IdMappingArrayOffset)
                                     );
    if (EFI_ERROR (Status)) {
      goto error_handler;
    }

    Offset += NodeSize;
  }

  for (Index = 0; Index < DevCount; Index++, NodeId++) {
    NodeSize = PlatformDeviceNodeSize (&DevList[Index]);
    if (NodeSize > MAX_UINT16) {
      Status = EFI_INVALID_PARAMETER;
      goto error_handler;
    }

    DevNode                       = (EFI_ACPI_6_6_RIMT_PLATFORM_DEVICE_NODE_STRUCTURE *)(Base + Offset);
    DevNode->Header.Type          = RimtNodePlatform;
    DevNode->Header.Revision      = EFI_ACPI_6_6_RIMT_PLATFORM_DEVICE_NODE_STRUCTURE_VERSION;
    DevNode->Header.Length        = (UINT16)NodeSize;
    DevNode->Header.Id            = NodeId;
    DevNode->IdMappingArrayOffset = (UINT16)PlatformDeviceIdMapOffset (&DevList[Index]);
    DevNode->NumberOfIdMappings   = (UINT16)DevList[Index].IdMappingCount;
    CopyMem (
      DevNode->DeviceObjectName,
      DevList[Index].DeviceObjectName,
      AsciiStrSize (DevList[Index].DeviceObjectName)
      );
    Status = AddIdMappings (
               CfgMgrProtocol,
               DevList[Index].IdMappingToken,
               DevList[Index].IdMappingCount,
               IommuList,
               IommuOffsets,
               IommuCount,
               (EFI_ACPI_6_6_RIMT_ID_MAPPING_STRUCTURE *)((UINT8 *)DevNode + DevNode->IdMappingArrayOffset)
               );
    if (EFI_ERROR (Status)) {
      goto error_handler;
    }

    Offset += NodeSize;
  }

  ASSERT (Offset == TableSize);
  FreePool (IommuOffsets);
  return EFI_SUCCESS;

error_handler:
  DEBUG ((DEBUG_ERROR, "ERROR: RIMT: Failed to build the table: %r\n", Status));
  if (IommuOffsets != NULL) {
    FreePool (IommuOffsets);
  }

  if (*Table != NULL) {
    FreePool (*Table);
    *Table = NULL;
  }

  return Status;
}

/** Free any resources allocated for constructing the RIMT.

  @param [in]      This           Pointer to the table generator.
  @param [in]      AcpiTableInfo  Pointer to the ACPI Table Info.
  @param [in]      CfgMgrProtocol Pointer to the Configuration Manager
                                  Protocol Interface.
  @param [in, out] Table          Pointer to the ACPI Table.

  @retval EFI_SUCCESS           The resources were freed successfully.
  @retval EFI_INVALID_PARAMETER The table pointer is NULL or invalid.
**/
STATIC
EFI_STATUS
EFIAPI
FreeRimtTableResources (
  IN      CONST ACPI_TABLE_GENERATOR                  *CONST  This,
  IN      CONST CM_STD_OBJ_ACPI_TABLE_INFO            *CONST  AcpiTableInfo,
  IN      CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  CfgMgrProtocol,
  IN OUT        EFI_ACPI_DESCRIPTION_HEADER          **CONST  Table
  )
{
  ASSERT (This != NULL);
  ASSERT (AcpiTableInfo != NULL);
  ASSERT (CfgMgrProtocol != NULL);
  ASSERT (AcpiTableInfo->TableGeneratorId == This->GeneratorID);
  ASSERT (AcpiTableInfo->AcpiTableSignature == This->AcpiTableSignature);

  if ((Table == NULL) || (*Table == NULL)) {
    ASSERT ((Table != NULL) && (*Table != NULL));
    return EFI_INVALID_PARAMETER;
  }

  FreePool (*Table);
  *Table = NULL;
  return EFI_SUCCESS;
}

/** The RIMT Table Generator revision.
*/
#define RIMT_GENERATOR_REVISION  CREATE_REVISION (1, 0)

/** The interface for the RIMT Table Generator.
*/
STATIC
CONST
ACPI_TABLE_GENERATOR  RimtGenerator = {
  // Generator ID
  CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdRimt),
  // Generator Description
  L"ACPI.STD.RIMT.GENERATOR",
  // ACPI Table Signature
  EFI_ACPI_6_6_RIMT_TABLE_SIGNATURE,
  // ACPI Table Revision supported by this Generator
  EFI_ACPI_6_6_RIMT_STRUCTURE_VERSION,
  // Minimum supported ACPI Table Revision
  EFI_ACPI_6_6_RIMT_STRUCTURE_VERSION,
  // Creator ID
  TABLE_GENERATOR_CREATOR_ID,
  // Creator Revision
  RIMT_GENERATOR_REVISION,
  // Build Table function
  BuildRimtTable,
  // Free Resource function
  FreeRimtTableResources,
  // Extended build function not needed
  NULL,
  // Extended build function not implemented by the generator.
  // Hence extended free resource function is not required.
  NULL
};

/** Register the Generator with the ACPI Table Factory.

  @param [in]  ImageHandle  The handle to the image.
  @param [in]  SystemTable  Pointer to the System Table.

  @retval EFI_SUCCESS           The Generator is registered.
  @retval EFI_INVALID_PARAMETER A parameter is invalid.
  @retval EFI_ALREADY_STARTED   The Generator for the Table ID
                                is already registered.
**/
EFI_STATUS
EFIAPI
AcpiRimtLibConstructor (
  IN  EFI_HANDLE        ImageHandle,
  IN  EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;

  Status = RegisterAcpiTableGenerator (&RimtGenerator);
  DEBUG ((DEBUG_INFO, "RIMT: Register Generator. Status = %r\n", Status));
  ASSERT_EFI_ERROR (Status);
  return Status;
}

/** Deregister the Generator from the ACPI Table Factory.

  @param [in]  ImageHandle  The handle to the image.
  @param [in]  SystemTable  Pointer to the System Table.

  @retval EFI_SUCCESS           The Generator is deregistered.
  @retval EFI_INVALID_PARAMETER A parameter is invalid.
  @retval EFI_NOT_FOUND         The Generator is not registered.
**/
EFI_STATUS
EFIAPI
AcpiRimtLibDestructor (
  IN  EFI_HANDLE        ImageHandle,
  IN  EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;

  Status = DeregisterAcpiTableGenerator (&RimtGenerator);
  DEBUG ((DEBUG_INFO, "RIMT: Deregister Generator. Status = %r\n", Status));
  ASSERT_EFI_ERROR (Status);
  return Status;
}
