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
#include <Library/CmObjHelperLib.h>
#include <Library/TableHelperLib.h>
#include <Protocol/ConfigurationManagerProtocol.h>

/** RISC-V RIMT Generator

Requirements:
  The following Configuration Manager Object(s) are used by this Generator:
  - ERiscVObjRimtIommuInfo (at least one)
  - ERiscVObjRimtInterruptWireInfo (referenced by an IOMMU's InterruptWireToken)
  - EArchCommonObjProximityDomainInfo (referenced by an IOMMU's
    ProximityDomainToken)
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

/// IOMMU node Flags (RIMT Table 3): the IOMMU is a PCIe device.
#define RIMT_IOMMU_FLAG_PCIE  (1U << RIMT_IOMMU_FLAGS_TYPE_BIT_OFFSET)

/// IOMMU node Flags (RIMT Table 3): the Proximity Domain is valid.
#define RIMT_IOMMU_FLAG_PROXIMITY_DOMAIN  (1U << RIMT_IOMMU_FLAGS_PROXIMITY_DOMAIN_BIT_OFFSET)

/// Bits a CM_RISCV_RIMT_IOMMU_INFO may set in Flags: the generator owns bit 1.
#define RIMT_CM_IOMMU_FLAGS_VALID  RIMT_IOMMU_FLAG_PCIE

/// Interrupt Wire Flags bit 0 (RIMT Table 4): 1 = level, 0 = edge triggered.
#define RIMT_WIRE_FLAG_LEVEL  BIT0

/// Interrupt Wire Flags bit 1 (RIMT Table 4): 1 = active high, 0 = active low.
#define RIMT_WIRE_FLAG_ACTIVE_HIGH  BIT1

/// Defined bits of the Extended Interrupt flags (EFI_ACPI_EXTENDED_INTERRUPT_FLAG_xxx).
#define EXTENDED_INTERRUPT_FLAGS_VALID  (BIT4 | BIT3 | BIT2 | BIT1 | BIT0)

/// Defined bits of the PCIe RC node and ID mapping Flags (Tables 5, 6): ATS, PRI.
#define RIMT_ATS_PRI_FLAGS_VALID  ((1U << RIMT_PCIERC_FLAGS_ATS_BIT_OFFSET) | \
                                   (1U << RIMT_PCIERC_FLAGS_PRI_BIT_OFFSET))

/** Get the ID mappings a node refers to.

  @param [in]  CfgMgrProtocol  The Configuration Manager protocol.
  @param [in]  Token           Token of the CM_RISCV_RIMT_ID_MAPPING_INFO
                               array; CM_NULL_TOKEN for none.
  @param [out] MapList         The mappings; NULL when there are none.
  @param [out] MapCount        Their number.

  @retval EFI_SUCCESS  Success, including a node without mappings.
  @return              Errors from the Configuration Manager.
**/
STATIC
EFI_STATUS
GetIdMappings (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  CfgMgrProtocol,
  IN        CM_OBJECT_TOKEN                               Token,
  OUT       CM_RISCV_RIMT_ID_MAPPING_INFO                 **MapList,
  OUT       UINT32                                        *MapCount
  )
{
  *MapList  = NULL;
  *MapCount = 0;
  if (Token == CM_NULL_TOKEN) {
    return EFI_SUCCESS;
  }

  return GetERiscVObjRimtIdMappingInfo (CfgMgrProtocol, Token, MapList, MapCount);
}

/** Find the IOMMU a token names.

  @param [in]  IommuList   The IOMMU objects.
  @param [in]  IommuCount  Number of IOMMU objects.
  @param [in]  Token       The IOMMU token.
  @param [out] Index       Index of the IOMMU in IommuList.

  @retval EFI_SUCCESS    Found.
  @retval EFI_NOT_FOUND  No IOMMU carries that token.
**/
STATIC
EFI_STATUS
FindIommu (
  IN  CONST CM_RISCV_RIMT_IOMMU_INFO  *IommuList,
  IN        UINT32                    IommuCount,
  IN        CM_OBJECT_TOKEN           Token,
  OUT       UINT32                    *Index
  )
{
  UINT32  Iommu;

  if (Token == CM_NULL_TOKEN) {
    return EFI_NOT_FOUND;
  }

  for (Iommu = 0; Iommu < IommuCount; Iommu++) {
    if (IommuList[Iommu].Token == Token) {
      *Index = Iommu;
      return EFI_SUCCESS;
    }
  }

  return EFI_NOT_FOUND;
}

/** Whether two source ID ranges overlap.

  NumIds is a count (RIMT Table 6: "Number of IDs in the range"), not the
  count minus one IORT uses.

  @param [in] MapA  A mapping.
  @param [in] MapB  Another mapping.

  @retval TRUE   The ranges share at least one source ID.
  @retval FALSE  They do not.
**/
STATIC
BOOLEAN
IdRangesOverlap (
  IN CONST CM_RISCV_RIMT_ID_MAPPING_INFO  *MapA,
  IN CONST CM_RISCV_RIMT_ID_MAPPING_INFO  *MapB
  )
{
  return ((UINT64)MapA->SourceIdBase < (UINT64)MapB->SourceIdBase + MapB->NumIds) &&
         ((UINT64)MapB->SourceIdBase < (UINT64)MapA->SourceIdBase + MapA->NumIds);
}

/** Validate the ID mappings of one node (RIMT Table 6).

  Within one node no two ranges may overlap (section 2.1.2: "A range of
  source IDs must map to a single IOMMU only"), and each mapping must name
  an IOMMU of the table.

  @param [in] MapList     The mappings.
  @param [in] MapCount    Their number.
  @param [in] IommuList   The IOMMU objects.
  @param [in] IommuCount  Number of IOMMU objects.

  @retval EFI_SUCCESS            Valid.
  @retval EFI_INVALID_PARAMETER  A mapping is invalid.
  @retval EFI_NOT_FOUND          A mapping names no IOMMU.
**/
STATIC
EFI_STATUS
ValidateIdMappings (
  IN CONST CM_RISCV_RIMT_ID_MAPPING_INFO  *MapList,
  IN       UINT32                         MapCount,
  IN CONST CM_RISCV_RIMT_IOMMU_INFO       *IommuList,
  IN       UINT32                         IommuCount
  )
{
  EFI_STATUS  Status;
  UINT32      Index;
  UINT32      Other;
  UINT32      Iommu;

  for (Index = 0; Index < MapCount; Index++) {
    if ((MapList[Index].NumIds == 0) ||
        ((MapList[Index].Flags & ~RIMT_ATS_PRI_FLAGS_VALID) != 0))
    {
      DEBUG ((DEBUG_ERROR, "ERROR: RIMT: ID mapping %d: empty range or reserved flags\n", Index));
      return EFI_INVALID_PARAMETER;
    }

    for (Other = 0; Other < Index; Other++) {
      if (IdRangesOverlap (&MapList[Index], &MapList[Other])) {
        DEBUG ((DEBUG_ERROR, "ERROR: RIMT: ID mappings %d and %d overlap\n", Other, Index));
        return EFI_INVALID_PARAMETER;
      }
    }

    Status = FindIommu (IommuList, IommuCount, MapList[Index].IommuToken, &Iommu);
    if (EFI_ERROR (Status)) {
      DEBUG ((DEBUG_ERROR, "ERROR: RIMT: ID mapping %d names no IOMMU (token %p)\n", Index, MapList[Index].IommuToken));
      return Status;
    }
  }

  return EFI_SUCCESS;
}

/** Validate an IOMMU object and count its interrupt wires (RIMT Tables 3, 4).

  @param [in]  CfgMgrProtocol  The Configuration Manager protocol.
  @param [in]  Iommu           The IOMMU object.
  @param [out] WireCount       Number of interrupt wires.

  @retval EFI_SUCCESS            Valid.
  @retval EFI_INVALID_PARAMETER  The object is invalid.
  @return                        Errors from the Configuration Manager.
**/
STATIC
EFI_STATUS
ValidateIommuNode (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  CfgMgrProtocol,
  IN  CONST CM_RISCV_RIMT_IOMMU_INFO                      *Iommu,
  OUT       UINT32                                        *WireCount
  )
{
  EFI_STATUS                         Status;
  CM_RISCV_RIMT_INTERRUPT_WIRE_INFO  *WireList;
  UINT32                             Wire;
  UINT32                             DomainId;

  *WireCount = 0;
  if ((Iommu->Flags & ~RIMT_CM_IOMMU_FLAGS_VALID) != 0) {
    DEBUG ((DEBUG_ERROR, "ERROR: RIMT: IOMMU %p: reserved flags 0x%x\n", Iommu->Token, Iommu->Flags));
    return EFI_INVALID_PARAMETER;
  }

  if (Iommu->ProximityDomainToken != CM_NULL_TOKEN) {
    Status = GetProximityDomainId (CfgMgrProtocol, 0, Iommu->ProximityDomainToken, &DomainId);
    if (EFI_ERROR (Status)) {
      DEBUG ((DEBUG_ERROR, "ERROR: RIMT: IOMMU %p: proximity domain: %r\n", Iommu->Token, Status));
      return Status;
    }
  }

  if (Iommu->InterruptWireToken == CM_NULL_TOKEN) {
    return EFI_SUCCESS;
  }

  Status = GetERiscVObjRimtInterruptWireInfo (CfgMgrProtocol, Iommu->InterruptWireToken, &WireList, WireCount);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "ERROR: RIMT: IOMMU %p interrupt wires: %r\n", Iommu->Token, Status));
    return Status;
  }

  for (Wire = 0; Wire < *WireCount; Wire++) {
    if ((WireList[Wire].Flags & ~EXTENDED_INTERRUPT_FLAGS_VALID) != 0) {
      DEBUG ((DEBUG_ERROR, "ERROR: RIMT: IOMMU %p wire %d: reserved flags 0x%x\n", Iommu->Token, Wire, WireList[Wire].Flags));
      return EFI_INVALID_PARAMETER;
    }
  }

  return EFI_SUCCESS;
}

/** Validate a PCIe root complex object and count its ID mappings (RIMT Table 5).

  @param [in]  CfgMgrProtocol  The Configuration Manager protocol.
  @param [in]  Rc              The root complex object.
  @param [in]  IommuList       The IOMMU objects.
  @param [in]  IommuCount      Number of IOMMU objects.
  @param [out] MapCount        Number of ID mappings.

  @retval EFI_SUCCESS            Valid.
  @retval EFI_INVALID_PARAMETER  The object is invalid.
  @return                        Errors from the Configuration Manager.
**/
STATIC
EFI_STATUS
ValidatePcieRcNode (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  CfgMgrProtocol,
  IN  CONST CM_RISCV_RIMT_PCIE_RC_INFO                    *Rc,
  IN  CONST CM_RISCV_RIMT_IOMMU_INFO                      *IommuList,
  IN        UINT32                                        IommuCount,
  OUT       UINT32                                        *MapCount
  )
{
  EFI_STATUS                     Status;
  CM_RISCV_RIMT_ID_MAPPING_INFO  *MapList;

  if ((Rc->Flags & ~RIMT_ATS_PRI_FLAGS_VALID) != 0) {
    DEBUG ((DEBUG_ERROR, "ERROR: RIMT: PCIe RC %p: reserved flags 0x%x\n", Rc->Token, Rc->Flags));
    return EFI_INVALID_PARAMETER;
  }

  Status = GetIdMappings (CfgMgrProtocol, Rc->IdMappingToken, &MapList, MapCount);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "ERROR: RIMT: PCIe RC %p ID mappings: %r\n", Rc->Token, Status));
    return Status;
  }

  return ValidateIdMappings (MapList, *MapCount, IommuList, IommuCount);
}

/** Check that root complexes sharing a PCIe segment have disjoint source ID
    ranges.

  RIMT section 2.1.2: "If there are multiple root complexes with the same
  PCIe segment number, then their source ID ranges must not overlap."

  @param [in] CfgMgrProtocol  The Configuration Manager protocol.
  @param [in] RcList          The root complex objects.
  @param [in] RcCount         Their number.

  @retval EFI_SUCCESS            The ranges are disjoint.
  @retval EFI_INVALID_PARAMETER  Two root complexes of a segment overlap.
  @return                        Errors from the Configuration Manager.
**/
STATIC
EFI_STATUS
ValidatePcieRcSegments (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  CfgMgrProtocol,
  IN  CONST CM_RISCV_RIMT_PCIE_RC_INFO                    *RcList,
  IN        UINT32                                        RcCount
  )
{
  EFI_STATUS                     Status;
  CM_RISCV_RIMT_ID_MAPPING_INFO  *MapsA;
  CM_RISCV_RIMT_ID_MAPPING_INFO  *MapsB;
  UINT32                         CountA;
  UINT32                         CountB;
  UINT32                         RcA;
  UINT32                         RcB;
  UINT32                         MapA;
  UINT32                         MapB;

  for (RcA = 0; RcA < RcCount; RcA++) {
    for (RcB = 0; RcB < RcA; RcB++) {
      if (RcList[RcA].PcieSegmentNumber != RcList[RcB].PcieSegmentNumber) {
        continue;
      }

      Status = GetIdMappings (CfgMgrProtocol, RcList[RcA].IdMappingToken, &MapsA, &CountA);
      if (EFI_ERROR (Status)) {
        return Status;
      }

      Status = GetIdMappings (CfgMgrProtocol, RcList[RcB].IdMappingToken, &MapsB, &CountB);
      if (EFI_ERROR (Status)) {
        return Status;
      }

      for (MapA = 0; MapA < CountA; MapA++) {
        for (MapB = 0; MapB < CountB; MapB++) {
          if (IdRangesOverlap (&MapsA[MapA], &MapsB[MapB])) {
            DEBUG ((
              DEBUG_ERROR,
              "ERROR: RIMT: PCIe RCs %d and %d of segment %d have overlapping source IDs\n",
              RcB,
              RcA,
              RcList[RcA].PcieSegmentNumber
              ));
            return EFI_INVALID_PARAMETER;
          }
        }
      }
    }
  }

  return EFI_SUCCESS;
}

/** Validate a platform device object and count its ID mappings (RIMT Table 7).

  @param [in]  CfgMgrProtocol  The Configuration Manager protocol.
  @param [in]  Dev             The platform device object.
  @param [in]  IommuList       The IOMMU objects.
  @param [in]  IommuCount      Number of IOMMU objects.
  @param [out] MapCount        Number of ID mappings.

  @retval EFI_SUCCESS            Valid.
  @retval EFI_INVALID_PARAMETER  The object is invalid.
  @return                        Errors from the Configuration Manager.
**/
STATIC
EFI_STATUS
ValidatePlatformDeviceNode (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  CfgMgrProtocol,
  IN  CONST CM_RISCV_RIMT_PLATFORM_DEVICE_INFO            *Dev,
  IN  CONST CM_RISCV_RIMT_IOMMU_INFO                      *IommuList,
  IN        UINT32                                        IommuCount,
  OUT       UINT32                                        *MapCount
  )
{
  EFI_STATUS                     Status;
  CM_RISCV_RIMT_ID_MAPPING_INFO  *MapList;
  UINTN                          NameLength;

  NameLength = AsciiStrnLenS (Dev->DeviceObjectName, MAX_RIMT_DEVICE_OBJECT_NAME_LENGTH);
  if ((NameLength == 0) || (NameLength == MAX_RIMT_DEVICE_OBJECT_NAME_LENGTH)) {
    DEBUG ((DEBUG_ERROR, "ERROR: RIMT: platform device %p: empty or unterminated name\n", Dev->Token));
    return EFI_INVALID_PARAMETER;
  }

  Status = GetIdMappings (CfgMgrProtocol, Dev->IdMappingToken, &MapList, MapCount);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "ERROR: RIMT: platform device %p ID mappings: %r\n", Dev->Token, Status));
    return Status;
  }

  return ValidateIdMappings (MapList, *MapCount, IommuList, IommuCount);
}

/** Size of an IOMMU node with its interrupt wire array (RIMT Tables 3, 4).

  @param [in] WireCount  Number of interrupt wires.

  @return The node size in bytes.
**/
STATIC
UINT32
IommuNodeSize (
  IN UINT32  WireCount
  )
{
  return sizeof (EFI_ACPI_6_6_RIMT_IOMMU_NODE_STRUCTURE) +
         WireCount * sizeof (EFI_ACPI_6_6_RIMT_INTERRUPT_WIRE_STRUCTURE);
}

/** Size of a PCIe root complex node with its ID mappings (RIMT Tables 5, 6).

  @param [in] MapCount  Number of ID mappings.

  @return The node size in bytes.
**/
STATIC
UINT32
PcieRcNodeSize (
  IN UINT32  MapCount
  )
{
  return sizeof (EFI_ACPI_6_6_RIMT_PCIE_ROOT_COMPLEX_NODE_STRUCTURE) +
         MapCount * sizeof (EFI_ACPI_6_6_RIMT_ID_MAPPING_STRUCTURE);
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

  @param [in] Dev       The platform device object.
  @param [in] MapCount  Number of ID mappings.

  @return The node size in bytes.
**/
STATIC
UINT32
PlatformDeviceNodeSize (
  IN CONST CM_RISCV_RIMT_PLATFORM_DEVICE_INFO  *Dev,
  IN       UINT32                              MapCount
  )
{
  return PlatformDeviceIdMapOffset (Dev) +
         MapCount * sizeof (EFI_ACPI_6_6_RIMT_ID_MAPPING_STRUCTURE);
}

/** Write the ID mapping array of a node (RIMT Table 6).

  The mappings were checked by ValidateIdMappings.

  @param [in]  CfgMgrProtocol  The Configuration Manager protocol.
  @param [in]  Token           Token of the CM_RISCV_RIMT_ID_MAPPING_INFO array.
  @param [in]  IommuList       The IOMMU objects.
  @param [in]  IommuOffsets    Their node offsets in the table.
  @param [in]  IommuCount      Number of IOMMU objects.
  @param [out] Map             Where to write the array.

  @retval EFI_SUCCESS  Written.
  @return              Errors from the Configuration Manager.
**/
STATIC
EFI_STATUS
AddIdMappings (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  CfgMgrProtocol,
  IN        CM_OBJECT_TOKEN                               Token,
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
  UINT32                         Iommu;

  Status = GetIdMappings (CfgMgrProtocol, Token, &MapList, &MapCount);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  for (Index = 0; Index < MapCount; Index++) {
    Status = FindIommu (IommuList, IommuCount, MapList[Index].IommuToken, &Iommu);
    if (EFI_ERROR (Status)) {
      return Status;
    }

    Map[Index].SourceIdBase            = MapList[Index].SourceIdBase;
    Map[Index].NumberOfIDs             = MapList[Index].NumIds;
    Map[Index].DestinationDeviceIdBase = MapList[Index].DestinationDeviceIdBase;
    Map[Index].DestinationIommuOffset  = IommuOffsets[Iommu];
    Map[Index].Flags                   = MapList[Index].Flags;
  }

  return EFI_SUCCESS;
}

/** Write an IOMMU node and its interrupt wire array (RIMT Tables 3, 4).

  The object was checked by ValidateIommuNode.

  @param [in]  CfgMgrProtocol  The Configuration Manager protocol.
  @param [in]  Iommu           The IOMMU object.
  @param [in]  NodeId          The node ID.
  @param [in]  NodeSize        The node size, from IommuNodeSize.
  @param [out] Node            Where to write the node.

  @retval EFI_SUCCESS  Written.
  @return              Errors from the Configuration Manager.
**/
STATIC
EFI_STATUS
AddIommuNode (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  CfgMgrProtocol,
  IN  CONST CM_RISCV_RIMT_IOMMU_INFO                      *Iommu,
  IN        UINT16                                        NodeId,
  IN        UINT16                                        NodeSize,
  OUT       EFI_ACPI_6_6_RIMT_IOMMU_NODE_STRUCTURE        *Node
  )
{
  EFI_STATUS                                  Status;
  CM_RISCV_RIMT_INTERRUPT_WIRE_INFO           *WireList;
  UINT32                                      WireCount;
  UINT32                                      Wire;
  EFI_ACPI_6_6_RIMT_INTERRUPT_WIRE_STRUCTURE  *WireNode;

  Node->Header.Type     = RimtNodeIommu;
  Node->Header.Revision = EFI_ACPI_6_6_RIMT_IOMMU_NODE_STRUCTURE_VERSION;
  Node->Header.Length   = NodeSize;
  Node->Header.Id       = NodeId;
  CopyMem (&Node->HardwareId, Iommu->HardwareId, RISCV_HWID_LENGTH);
  Node->BaseAddress       = Iommu->BaseAddress;
  Node->Flags             = Iommu->Flags;
  Node->PcieSegmentNumber = Iommu->PcieSegmentNumber;
  Node->PcieBdf           = Iommu->PcieBdf;
  // Table 3 makes the offset valid only with wires; it is written
  // either way, as the start of the (possibly empty) array.
  Node->InterruptWireArrayOffset = sizeof (EFI_ACPI_6_6_RIMT_IOMMU_NODE_STRUCTURE);

  if (Iommu->ProximityDomainToken != CM_NULL_TOKEN) {
    Status = GetProximityDomainId (CfgMgrProtocol, 0, Iommu->ProximityDomainToken, &Node->ProximityDomain);
    if (EFI_ERROR (Status)) {
      return Status;
    }

    Node->Flags |= RIMT_IOMMU_FLAG_PROXIMITY_DOMAIN;
  }

  if (Iommu->InterruptWireToken == CM_NULL_TOKEN) {
    return EFI_SUCCESS;
  }

  Status = GetERiscVObjRimtInterruptWireInfo (CfgMgrProtocol, Iommu->InterruptWireToken, &WireList, &WireCount);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Node->NumberOfInterruptWires = (UINT16)WireCount;
  WireNode                     = (EFI_ACPI_6_6_RIMT_INTERRUPT_WIRE_STRUCTURE *)((UINT8 *)Node + Node->InterruptWireArrayOffset);
  for (Wire = 0; Wire < WireCount; Wire++) {
    // The RIMT encodes mode and polarity in the opposite sense of the
    // Extended Interrupt flags: 1 = level, 1 = active high (Table 4).
    WireNode[Wire].InterruptNumber = WireList[Wire].Interrupt;
    WireNode[Wire].Flags           =
      (((WireList[Wire].Flags & EFI_ACPI_EXTENDED_INTERRUPT_FLAG_MODE_MASK) == 0) ? RIMT_WIRE_FLAG_LEVEL : 0) |
      (((WireList[Wire].Flags & EFI_ACPI_EXTENDED_INTERRUPT_FLAG_POLARITY_MASK) == 0) ? RIMT_WIRE_FLAG_ACTIVE_HIGH : 0);
  }

  return EFI_SUCCESS;
}

/** Write a PCIe root complex node and its ID mappings (RIMT Tables 5, 6).

  @param [in]  CfgMgrProtocol  The Configuration Manager protocol.
  @param [in]  Rc              The root complex object.
  @param [in]  NodeId          The node ID.
  @param [in]  NodeSize        The node size, from PcieRcNodeSize.
  @param [in]  MapCount        Number of ID mappings.
  @param [in]  IommuList       The IOMMU objects.
  @param [in]  IommuOffsets    Their node offsets in the table.
  @param [in]  IommuCount      Number of IOMMU objects.
  @param [out] Node            Where to write the node.

  @retval EFI_SUCCESS  Written.
  @return              Errors from the Configuration Manager.
**/
STATIC
EFI_STATUS
AddPcieRcNode (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL       *CONST   CfgMgrProtocol,
  IN  CONST CM_RISCV_RIMT_PCIE_RC_INFO                          *Rc,
  IN        UINT16                                              NodeId,
  IN        UINT16                                              NodeSize,
  IN        UINT32                                              MapCount,
  IN  CONST CM_RISCV_RIMT_IOMMU_INFO                            *IommuList,
  IN  CONST UINT32                                              *IommuOffsets,
  IN        UINT32                                              IommuCount,
  OUT       EFI_ACPI_6_6_RIMT_PCIE_ROOT_COMPLEX_NODE_STRUCTURE  *Node
  )
{
  Node->Header.Type          = RimtNodePcieRc;
  Node->Header.Revision      = EFI_ACPI_6_6_RIMT_PCIE_ROOT_COMPLEX_NODE_STRUCTURE_VERSION;
  Node->Header.Length        = NodeSize;
  Node->Header.Id            = NodeId;
  Node->Flags                = Rc->Flags;
  Node->PcieSegmentNumber    = Rc->PcieSegmentNumber;
  Node->IdMappingArrayOffset = sizeof (EFI_ACPI_6_6_RIMT_PCIE_ROOT_COMPLEX_NODE_STRUCTURE);
  Node->NumberOfIdMappings   = (UINT16)MapCount;

  return AddIdMappings (
           CfgMgrProtocol,
           Rc->IdMappingToken,
           IommuList,
           IommuOffsets,
           IommuCount,
           (EFI_ACPI_6_6_RIMT_ID_MAPPING_STRUCTURE *)((UINT8 *)Node + Node->IdMappingArrayOffset)
           );
}

/** Write a platform device node and its ID mappings (RIMT Tables 6, 7).

  @param [in]  CfgMgrProtocol  The Configuration Manager protocol.
  @param [in]  Dev             The platform device object.
  @param [in]  NodeId          The node ID.
  @param [in]  NodeSize        The node size, from PlatformDeviceNodeSize.
  @param [in]  MapCount        Number of ID mappings.
  @param [in]  IommuList       The IOMMU objects.
  @param [in]  IommuOffsets    Their node offsets in the table.
  @param [in]  IommuCount      Number of IOMMU objects.
  @param [out] Node            Where to write the node.

  @retval EFI_SUCCESS  Written.
  @return              Errors from the Configuration Manager.
**/
STATIC
EFI_STATUS
AddPlatformDeviceNode (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL     *CONST   CfgMgrProtocol,
  IN  CONST CM_RISCV_RIMT_PLATFORM_DEVICE_INFO                *Dev,
  IN        UINT16                                            NodeId,
  IN        UINT16                                            NodeSize,
  IN        UINT32                                            MapCount,
  IN  CONST CM_RISCV_RIMT_IOMMU_INFO                          *IommuList,
  IN  CONST UINT32                                            *IommuOffsets,
  IN        UINT32                                            IommuCount,
  OUT       EFI_ACPI_6_6_RIMT_PLATFORM_DEVICE_NODE_STRUCTURE  *Node
  )
{
  Node->Header.Type          = RimtNodePlatform;
  Node->Header.Revision      = EFI_ACPI_6_6_RIMT_PLATFORM_DEVICE_NODE_STRUCTURE_VERSION;
  Node->Header.Length        = NodeSize;
  Node->Header.Id            = NodeId;
  Node->IdMappingArrayOffset = (UINT16)PlatformDeviceIdMapOffset (Dev);
  Node->NumberOfIdMappings   = (UINT16)MapCount;
  CopyMem (Node->DeviceObjectName, Dev->DeviceObjectName, AsciiStrSize (Dev->DeviceObjectName));

  return AddIdMappings (
           CfgMgrProtocol,
           Dev->IdMappingToken,
           IommuList,
           IommuOffsets,
           IommuCount,
           (EFI_ACPI_6_6_RIMT_ID_MAPPING_STRUCTURE *)((UINT8 *)Node + Node->IdMappingArrayOffset)
           );
}

/** Construct the RIMT.

  The nodes are laid out IOMMUs first, then PCIe root complexes, then
  platform devices; a node's ID is its index in that array (Tables 3, 5, 7:
  "It can be simply the array index in the RIMT node array"). Every object
  is validated before the table is sized and written.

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
  EFI_STATUS                          Status;
  CM_RISCV_RIMT_IOMMU_INFO            *IommuList;
  UINT32                              IommuCount;
  CM_RISCV_RIMT_PCIE_RC_INFO          *RcList;
  UINT32                              RcCount;
  CM_RISCV_RIMT_PLATFORM_DEVICE_INFO  *DevList;
  UINT32                              DevCount;
  UINT32                              *Counts;
  UINT32                              *IommuOffsets;
  UINT32                              *NodeCounts;
  UINT32                              NodeCount;
  UINT32                              *NodeSizes;
  UINT64                              TableSize;
  UINT32                              Offset;
  UINT32                              Index;
  UINT32                              Node;
  UINT8                               *Base;
  EFI_ACPI_6_6_RIMT_STRUCTURE         *Rimt;

  ASSERT (This != NULL);
  ASSERT (AcpiTableInfo != NULL);
  ASSERT (CfgMgrProtocol != NULL);
  ASSERT (Table != NULL);
  ASSERT (AcpiTableInfo->TableGeneratorId == This->GeneratorID);
  ASSERT (AcpiTableInfo->AcpiTableSignature == This->AcpiTableSignature);

  *Table   = NULL;
  Counts   = NULL;
  RcList   = NULL;
  DevList  = NULL;
  RcCount  = 0;
  DevCount = 0;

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

  // Per node, in table order: its wire or ID mapping count and its size;
  // per IOMMU, its offset in the table.
  NodeCount = IommuCount + RcCount + DevCount;
  Counts    = AllocateZeroPool ((2 * NodeCount + IommuCount) * sizeof (UINT32));
  if (Counts == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  NodeCounts   = Counts;
  NodeSizes    = Counts + NodeCount;
  IommuOffsets = Counts + 2 * NodeCount;

  // Validate every object and size its node.
  Node = 0;
  for (Index = 0; Index < IommuCount; Index++, Node++) {
    Status = ValidateIommuNode (CfgMgrProtocol, &IommuList[Index], &NodeCounts[Node]);
    if (EFI_ERROR (Status)) {
      goto error_handler;
    }

    NodeSizes[Node] = IommuNodeSize (NodeCounts[Node]);
  }

  for (Index = 0; Index < RcCount; Index++, Node++) {
    Status = ValidatePcieRcNode (CfgMgrProtocol, &RcList[Index], IommuList, IommuCount, &NodeCounts[Node]);
    if (EFI_ERROR (Status)) {
      goto error_handler;
    }

    NodeSizes[Node] = PcieRcNodeSize (NodeCounts[Node]);
  }

  Status = ValidatePcieRcSegments (CfgMgrProtocol, RcList, RcCount);
  if (EFI_ERROR (Status)) {
    goto error_handler;
  }

  for (Index = 0; Index < DevCount; Index++, Node++) {
    Status = ValidatePlatformDeviceNode (CfgMgrProtocol, &DevList[Index], IommuList, IommuCount, &NodeCounts[Node]);
    if (EFI_ERROR (Status)) {
      goto error_handler;
    }

    NodeSizes[Node] = PlatformDeviceNodeSize (&DevList[Index], NodeCounts[Node]);
  }

  TableSize = sizeof (EFI_ACPI_6_6_RIMT_STRUCTURE);
  for (Node = 0; Node < NodeCount; Node++) {
    if ((NodeSizes[Node] > MAX_UINT16) || (NodeCounts[Node] > MAX_UINT16)) {
      DEBUG ((DEBUG_ERROR, "ERROR: RIMT: node %d is too large\n", Node));
      Status = EFI_INVALID_PARAMETER;
      goto error_handler;
    }

    if (Node < IommuCount) {
      IommuOffsets[Node] = (UINT32)TableSize;
    }

    TableSize += NodeSizes[Node];
  }

  if ((TableSize > MAX_UINT32) || (NodeCount > MAX_UINT16)) {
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

  Rimt->NumberOfRimtNodes     = NodeCount;
  Rimt->OffsetToRimtNodeArray = sizeof (EFI_ACPI_6_6_RIMT_STRUCTURE);
  Rimt->Reserved              = 0;

  Node   = 0;
  Offset = sizeof (EFI_ACPI_6_6_RIMT_STRUCTURE);
  for (Index = 0; Index < IommuCount; Index++, Node++) {
    Status = AddIommuNode (
               CfgMgrProtocol,
               &IommuList[Index],
               (UINT16)Node,
               (UINT16)NodeSizes[Node],
               (EFI_ACPI_6_6_RIMT_IOMMU_NODE_STRUCTURE *)(Base + Offset)
               );
    if (EFI_ERROR (Status)) {
      goto error_handler;
    }

    Offset += NodeSizes[Node];
  }

  for (Index = 0; Index < RcCount; Index++, Node++) {
    Status = AddPcieRcNode (
               CfgMgrProtocol,
               &RcList[Index],
               (UINT16)Node,
               (UINT16)NodeSizes[Node],
               NodeCounts[Node],
               IommuList,
               IommuOffsets,
               IommuCount,
               (EFI_ACPI_6_6_RIMT_PCIE_ROOT_COMPLEX_NODE_STRUCTURE *)(Base + Offset)
               );
    if (EFI_ERROR (Status)) {
      goto error_handler;
    }

    Offset += NodeSizes[Node];
  }

  for (Index = 0; Index < DevCount; Index++, Node++) {
    Status = AddPlatformDeviceNode (
               CfgMgrProtocol,
               &DevList[Index],
               (UINT16)Node,
               (UINT16)NodeSizes[Node],
               NodeCounts[Node],
               IommuList,
               IommuOffsets,
               IommuCount,
               (EFI_ACPI_6_6_RIMT_PLATFORM_DEVICE_NODE_STRUCTURE *)(Base + Offset)
               );
    if (EFI_ERROR (Status)) {
      goto error_handler;
    }

    Offset += NodeSizes[Node];
  }

  ASSERT (Offset == TableSize);
  FreePool (Counts);
  return EFI_SUCCESS;

error_handler:
  DEBUG ((DEBUG_ERROR, "ERROR: RIMT: Failed to build the table: %r\n", Status));
  if (Counts != NULL) {
    FreePool (Counts);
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
