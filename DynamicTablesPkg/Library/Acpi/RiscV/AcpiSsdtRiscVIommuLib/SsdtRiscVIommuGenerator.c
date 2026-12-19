/** @file
  RISC-V SSDT IOMMU namespace Generator.

  Copyright (c) Microsoft Corporation.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Reference(s):
  - RISC-V IO Mapping Table (RIMT) Specification, Version v1.0, Table 3
  - RISC-V IOMMU Architecture Specification, Version 1.0
**/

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
#include <Library/AcpiHelperLib.h>
#include <Library/TableHelperLib.h>
#include <Library/AmlLib/AmlLib.h>
#include <Protocol/ConfigurationManagerProtocol.h>

// _SB scope of the AML namespace.
#define SB_SCOPE  "\\_SB_"

/** Size of a RISC-V IOMMU's memory-mapped register file.

  KEY: the RISC-V IOMMU specification lays the registers out in one 4 KiB
  page (its register map ends at offset 0x1000); the RIMT IOMMU node
  carries only the base.
*/
#define RISCV_IOMMU_REG_SIZE  0x1000

/** RISC-V SSDT IOMMU namespace device Generator.

Requirements:
  The following Configuration Manager Object(s) are used by this Generator:
  - ERiscVObjRimtIommuInfo
  - ERiscVObjRimtInterruptWireInfo

  It describes every PLATFORM IOMMU (RIMT IOMMU node Flags bit 0 clear) as
  an ACPI device, _HID from the node's Hardware ID, so that an OS can bind
  a driver to it and match it to its RIMT node by base address. A PCIe
  IOMMU is a PCI function and needs no namespace device.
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

/** Generate one platform IOMMU device.

  ASL:
    Device (IMxx) {
      Name (_HID, "<Hardware ID>")
      Name (_UID, <Uid>)
      Name (_CRS, ResourceTemplate () {
        Memory32Fixed (ReadWrite, <base>, 0x1000)
        Interrupt (ResourceConsumer, <Edge|Level>, <ActiveHigh|ActiveLow>, Exclusive) { <GSI> }
        ...
      })
    }

  @param [in]  CfgMgrProtocol  The Configuration Manager protocol.
  @param [in]  Iommu           The IOMMU object.
  @param [in]  Uid             Unique ID of the device.
  @param [in]  ScopeNode       The \_SB scope node.

  @retval EFI_SUCCESS            Done.
  @retval EFI_UNSUPPORTED        The registers are above 4 GiB.
  @retval EFI_INVALID_PARAMETER  An object is invalid.
**/
STATIC
EFI_STATUS
GenerateIommuDevice (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  CfgMgrProtocol,
  IN  CONST CM_RISCV_RIMT_IOMMU_INFO                      *Iommu,
  IN        UINT32                                        Uid,
  IN        AML_OBJECT_NODE_HANDLE                        ScopeNode
  )
{
  EFI_STATUS                         Status;
  AML_OBJECT_NODE_HANDLE             DevNode;
  AML_OBJECT_NODE_HANDLE             CrsNode;
  CM_RISCV_RIMT_INTERRUPT_WIRE_INFO  *Wires;
  UINT32                             WireCount;
  UINT32                             Index;
  UINT32                             Gsi;
  CHAR8                              AslName[AML_NAME_SEG_SIZE + 1];
  CHAR8                              Hid[RISCV_HWID_LENGTH + 1];

  if ((Uid > 0xFF) ||
      ((Iommu->BaseAddress + RISCV_IOMMU_REG_SIZE) > MAX_UINT32))
  {
    // NOTE: a QWordMemory descriptor would describe registers above 4 GiB.
    return EFI_UNSUPPORTED;
  }

  CopyMem (AslName, "IMxx", AML_NAME_SEG_SIZE + 1);
  AslName[AML_NAME_SEG_SIZE - 1] = AsciiFromHex (Uid & 0xF);
  AslName[AML_NAME_SEG_SIZE - 2] = AsciiFromHex ((Uid >> 4) & 0xF);
  CopyMem (Hid, Iommu->HardwareId, RISCV_HWID_LENGTH);
  Hid[RISCV_HWID_LENGTH] = '\0';

  Status = AmlCodeGenDevice (AslName, ScopeNode, &DevNode);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = AmlCodeGenNameString ("_HID", Hid, DevNode, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = AmlCodeGenNameInteger ("_UID", Uid, DevNode, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = AmlCodeGenNameResourceTemplate ("_CRS", DevNode, &CrsNode);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = AmlCodeGenRdMemory32Fixed (
             TRUE,
             (UINT32)Iommu->BaseAddress,
             RISCV_IOMMU_REG_SIZE,
             CrsNode,
             NULL
             );
  if (EFI_ERROR (Status) || (Iommu->InterruptWireCount == 0)) {
    return Status;
  }

  Status = GetERiscVObjRimtInterruptWireInfo (
             CfgMgrProtocol,
             Iommu->InterruptWireToken,
             &Wires,
             &WireCount
             );
  if (EFI_ERROR (Status) || (WireCount != Iommu->InterruptWireCount)) {
    return EFI_ERROR (Status) ? Status : EFI_INVALID_PARAMETER;
  }

  // KEY: RIMT Table 4 flags: bit 0 = 1 level, bit 1 = 1 active high.
  for (Index = 0; Index < WireCount; Index++) {
    Gsi    = Wires[Index].InterruptNumber;
    Status = AmlCodeGenRdInterrupt (
               TRUE,
               (Wires[Index].Flags & BIT0) == 0,
               (Wires[Index].Flags & BIT1) == 0,
               FALSE,
               &Gsi,
               1,
               CrsNode,
               NULL
               );
    if (EFI_ERROR (Status)) {
      return Status;
    }
  }

  return EFI_SUCCESS;
}

/** Construct the SSDT describing the platform IOMMUs.

  @param [in]  This            Pointer to the table generator.
  @param [in]  AcpiTableInfo   Pointer to the ACPI Table Info.
  @param [in]  CfgMgrProtocol  Pointer to the Configuration Manager
                               Protocol Interface.
  @param [out] Table           Pointer to the constructed ACPI Table.

  @retval EFI_SUCCESS    Table generated successfully.
  @retval EFI_NOT_FOUND  No platform IOMMU.
**/
STATIC
EFI_STATUS
EFIAPI
BuildSsdtRiscVIommuTable (
  IN  CONST ACPI_TABLE_GENERATOR                  *CONST  This,
  IN  CONST CM_STD_OBJ_ACPI_TABLE_INFO            *CONST  AcpiTableInfo,
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  CfgMgrProtocol,
  OUT       EFI_ACPI_DESCRIPTION_HEADER          **CONST  Table
  )
{
  EFI_STATUS                Status;
  EFI_STATUS                Status1;
  AML_ROOT_NODE_HANDLE      RootNode;
  AML_OBJECT_NODE_HANDLE    ScopeNode;
  CM_RISCV_RIMT_IOMMU_INFO  *IommuList;
  UINT32                    IommuCount;
  UINT32                    Index;
  UINT32                    Uid;

  ASSERT (This != NULL);
  ASSERT (AcpiTableInfo != NULL);
  ASSERT (CfgMgrProtocol != NULL);
  ASSERT (Table != NULL);
  ASSERT (AcpiTableInfo->TableGeneratorId == This->GeneratorID);
  ASSERT (AcpiTableInfo->AcpiTableSignature == This->AcpiTableSignature);

  *Table = NULL;
  Status = GetERiscVObjRimtIommuInfo (CfgMgrProtocol, CM_NULL_TOKEN, &IommuList, &IommuCount);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = AddSsdtAcpiHeader (CfgMgrProtocol, This, AcpiTableInfo, &RootNode);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = AmlCodeGenScope (SB_SCOPE, RootNode, &ScopeNode);
  if (EFI_ERROR (Status)) {
    goto exit_handler;
  }

  Uid = 0;
  for (Index = 0; Index < IommuCount; Index++) {
    if ((IommuList[Index].Flags & BIT0) != 0) {
      continue;   // A PCIe IOMMU is a PCI function, not a namespace device.
    }

    Status = GenerateIommuDevice (CfgMgrProtocol, &IommuList[Index], Uid++, ScopeNode);
    if (EFI_ERROR (Status)) {
      DEBUG ((DEBUG_ERROR, "ERROR: SSDT-IOMMU: IOMMU %d: %r\n", Index, Status));
      goto exit_handler;
    }
  }

  if (Uid == 0) {
    Status = EFI_NOT_FOUND;
    goto exit_handler;
  }

  Status = AmlSerializeDefinitionBlock (RootNode, Table);

exit_handler:
  Status1 = AmlDeleteTree (RootNode);
  if (EFI_ERROR (Status1) && !EFI_ERROR (Status)) {
    Status = Status1;
  }

  return Status;
}

/** Free any resources allocated for constructing the table.

  @param [in]      This           Pointer to the ACPI table generator.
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
FreeSsdtRiscVIommuTable (
  IN      CONST ACPI_TABLE_GENERATOR                   *CONST   This,
  IN      CONST CM_STD_OBJ_ACPI_TABLE_INFO             *CONST   AcpiTableInfo,
  IN      CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL   *CONST   CfgMgrProtocol,
  IN OUT        EFI_ACPI_DESCRIPTION_HEADER            **CONST  Table
  )
{
  if ((Table == NULL) || (*Table == NULL)) {
    return EFI_INVALID_PARAMETER;
  }

  FreePool (*Table);
  *Table = NULL;
  return EFI_SUCCESS;
}

/** The SSDT RISC-V IOMMU Table Generator revision.
*/
#define SSDT_RISCV_IOMMU_GENERATOR_REVISION  CREATE_REVISION (1, 0)

/** The interface for the SSDT RISC-V IOMMU Table Generator.
*/
STATIC
CONST
ACPI_TABLE_GENERATOR  SsdtRiscVIommuGenerator = {
  // Generator ID
  CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdSsdtRiscVIommu),
  // Generator Description
  L"ACPI.STD.SSDT.RISCV.IOMMU.GENERATOR",
  // ACPI Table Signature
  EFI_ACPI_6_3_SECONDARY_SYSTEM_DESCRIPTION_TABLE_SIGNATURE,
  // ACPI Table Revision - Unused
  0,
  // Minimum ACPI Table Revision - Unused
  0,
  // Creator ID
  TABLE_GENERATOR_CREATOR_ID,
  // Creator Revision
  SSDT_RISCV_IOMMU_GENERATOR_REVISION,
  // Build table function.
  BuildSsdtRiscVIommuTable,
  // Free table function.
  FreeSsdtRiscVIommuTable,
  // Extended Build table function.
  NULL,
  // Extended free function.
  NULL,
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
AcpiSsdtRiscVIommuLibConstructor (
  IN  EFI_HANDLE        ImageHandle,
  IN  EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;

  Status = RegisterAcpiTableGenerator (&SsdtRiscVIommuGenerator);
  DEBUG ((DEBUG_INFO, "SSDT-IOMMU: Register Generator. Status = %r\n", Status));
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
AcpiSsdtRiscVIommuLibDestructor (
  IN  EFI_HANDLE        ImageHandle,
  IN  EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;

  Status = DeregisterAcpiTableGenerator (&SsdtRiscVIommuGenerator);
  DEBUG ((DEBUG_INFO, "SSDT-IOMMU: Deregister Generator. Status = %r\n", Status));
  ASSERT_EFI_ERROR (Status);
  return Status;
}
