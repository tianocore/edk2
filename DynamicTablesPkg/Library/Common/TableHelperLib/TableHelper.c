/** @file
  Table Helper

  Copyright (c) 2017 - 2026, Arm Limited. All rights reserved.<BR>
  Copyright (C) 2024 Advanced Micro Devices, Inc. All rights reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Protocol/AcpiTable.h>
#include <Library/BaseLib.h>
#include <Library/DebugLib.h>
#include <Library/BaseMemoryLib.h>

// Module specific include files.
#include <AcpiTableGenerator.h>
#include <ConfigurationManagerObject.h>
#include <Library/AmlLib/AmlLib.h>
#include <Library/TableHelperLib.h>
#include <Protocol/ConfigurationManagerProtocol.h>

/** The GetCgfMgrInfo function gets the CM_STD_OBJ_CONFIGURATION_MANAGER_INFO
    object from the Configuration Manager.

  @param [in]  CfgMgrProtocol Pointer to the Configuration Manager protocol
                              interface.
  @param [out] CfgMfrInfo     Pointer to the Configuration Manager Info
                              object structure.

  @retval EFI_SUCCESS           The object is returned.
  @retval EFI_INVALID_PARAMETER The Object ID is invalid.
  @retval EFI_NOT_FOUND         The requested Object is not found.
  @retval EFI_BAD_BUFFER_SIZE   The size returned by the Configuration
                                Manager is less than the Object size.
**/
EFI_STATUS
EFIAPI
GetCgfMgrInfo (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL      *CONST  CfgMgrProtocol,
  OUT       CM_STD_OBJ_CONFIGURATION_MANAGER_INFO             **CfgMfrInfo
  )
{
  EFI_STATUS         Status;
  CM_OBJ_DESCRIPTOR  CmObjectDesc;

  ASSERT (CfgMgrProtocol != NULL);
  ASSERT (CfgMfrInfo != NULL);

  *CfgMfrInfo = NULL;
  Status      = CfgMgrProtocol->GetObject (
                                  CfgMgrProtocol,
                                  CREATE_CM_STD_OBJECT_ID (EStdObjCfgMgrInfo),
                                  CM_NULL_TOKEN,
                                  &CmObjectDesc
                                  );
  if (EFI_ERROR (Status)) {
    DEBUG ((
      DEBUG_ERROR,
      "ERROR: Failed to Get Configuration Manager Info. Status = %r\n",
      Status
      ));
    return Status;
  }

  if (CmObjectDesc.ObjectId != CREATE_CM_STD_OBJECT_ID (EStdObjCfgMgrInfo)) {
    DEBUG ((
      DEBUG_ERROR,
      "ERROR: EStdObjCfgMgrInfo: Invalid ObjectId = 0x%x, expected Id = 0x%x\n",
      CmObjectDesc.ObjectId,
      CREATE_CM_STD_OBJECT_ID (EStdObjCfgMgrInfo)
      ));
    ASSERT (FALSE);
    return EFI_INVALID_PARAMETER;
  }

  if (CmObjectDesc.Size <
      (sizeof (CM_STD_OBJ_CONFIGURATION_MANAGER_INFO) * CmObjectDesc.Count))
  {
    DEBUG ((
      DEBUG_ERROR,
      "ERROR: EStdObjCfgMgrInfo: Buffer too small, size  = 0x%x\n",
      CmObjectDesc.Size
      ));
    ASSERT (FALSE);
    return EFI_BAD_BUFFER_SIZE;
  }

  *CfgMfrInfo = (CM_STD_OBJ_CONFIGURATION_MANAGER_INFO *)CmObjectDesc.Data;
  return Status;
}

/** Populate the OEM fields of an ACPI header from the table information.

  @param [in]  CfgMgrProtocol  Configuration Manager for an omitted OEM ID
                               or OEM revision.
  @param [in]  AcpiTableInfo   Platform information for this table.
  @param [in]  Generator       Optional generator supplying the TableId prefix.
  @param [in]  Signature       Signature used to construct a missing OEM Table ID.
  @param [out] AcpiHeader      Header whose OEM fields are to be populated.

  @retval EFI_SUCCESS            The OEM fields were populated.
  @retval EFI_INVALID_PARAMETER  A required fallback value is unavailable.
  @return                        An error returned by GetCgfMgrInfo ().
**/
STATIC
EFI_STATUS
SetAcpiOemInfo (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CfgMgrProtocol OPTIONAL,
  IN  CONST CM_STD_OBJ_ACPI_TABLE_INFO            *AcpiTableInfo,
  IN  CONST ACPI_TABLE_GENERATOR                  *Generator OPTIONAL,
  IN        UINT32                                Signature,
  OUT       EFI_ACPI_DESCRIPTION_HEADER           *AcpiHeader
  )
{
  EFI_STATUS                             Status;
  CM_STD_OBJ_CONFIGURATION_MANAGER_INFO  *CfgMgrInfo;
  CONST UINT8                            *OemId;
  UINT32                                 OemRevision;
  UINT32                                 TableIdPrefix;
  UINT64                                 OemTableId;

  OemId       = AcpiTableInfo->OemId;
  OemRevision = AcpiTableInfo->OemRevision;
  if ((OemId[0] == 0) || (OemRevision == 0)) {
    if (CfgMgrProtocol == NULL) {
      return EFI_INVALID_PARAMETER;
    }

    Status = GetCgfMgrInfo (CfgMgrProtocol, &CfgMgrInfo);
    if (EFI_ERROR (Status)) {
      return Status;
    }

    if (OemId[0] == 0) {
      OemId = CfgMgrInfo->OemId;
    }

    if (OemRevision == 0) {
      OemRevision = CfgMgrInfo->Revision;
    }
  }

  OemTableId = AcpiTableInfo->OemTableId;
  if (OemTableId == 0) {
    if (Signature == 0) {
      return EFI_INVALID_PARAMETER;
    }

    if ((Generator != NULL) && (Generator->TableId != 0)) {
      TableIdPrefix = Generator->TableId;
    } else {
      SetMem (&TableIdPrefix, sizeof (TableIdPrefix), ' ');
      CopyMem (&TableIdPrefix, OemId, AsciiStrnLenS ((CONST CHAR8 *)OemId, sizeof (TableIdPrefix)));
    }

    OemTableId = TableIdPrefix | LShiftU64 (Signature, 32);
  }

  if (AcpiTableInfo->OemId[0] == 0) {
    CopyMem (AcpiHeader->OemId, OemId, sizeof (AcpiHeader->OemId));
  } else {
    SetMem (AcpiHeader->OemId, sizeof (AcpiHeader->OemId), ' ');
    CopyMem (AcpiHeader->OemId, OemId, AsciiStrnLenS ((CONST CHAR8 *)OemId, sizeof (AcpiHeader->OemId)));
  }

  AcpiHeader->OemTableId  = OemTableId;
  AcpiHeader->OemRevision = OemRevision;
  return EFI_SUCCESS;
}

/** The AddAcpiHeader function updates the ACPI header structure pointed by
    the AcpiHeader. It utilizes the ACPI table Generator and the Configuration
    Manager protocol to obtain any information required for constructing the
    header.

  @param [in]     CfgMgrProtocol Pointer to the Configuration Manager
                                 protocol interface.
  @param [in]     Generator      Pointer to the ACPI table Generator.
  @param [in,out] AcpiHeader     Pointer to the ACPI table header to be
                                 updated.
  @param [in]     AcpiTableInfo  Pointer to the ACPI table info structure.
  @param [in]     Length         Length of the ACPI table.

  @retval EFI_SUCCESS           The ACPI table is updated successfully.
  @retval EFI_INVALID_PARAMETER A parameter is invalid.
  @retval EFI_NOT_FOUND         The required object information is not found.
  @retval EFI_BAD_BUFFER_SIZE   The size returned by the Configuration
                                Manager is less than the Object size for the
                                requested object.
**/
EFI_STATUS
EFIAPI
AddAcpiHeader (
  IN      CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  CfgMgrProtocol,
  IN      CONST ACPI_TABLE_GENERATOR                  *CONST  Generator,
  IN OUT  EFI_ACPI_DESCRIPTION_HEADER                 *CONST  AcpiHeader,
  IN      CONST CM_STD_OBJ_ACPI_TABLE_INFO            *CONST  AcpiTableInfo,
  IN      CONST UINT32                                        Length
  )
{
  EFI_STATUS  Status;

  ASSERT (CfgMgrProtocol != NULL);
  ASSERT (Generator != NULL);
  ASSERT (AcpiHeader != NULL);
  ASSERT (AcpiTableInfo != NULL);
  ASSERT (Length >= sizeof (EFI_ACPI_DESCRIPTION_HEADER));

  if ((CfgMgrProtocol == NULL) ||
      (Generator == NULL) ||
      (AcpiHeader == NULL) ||
      (AcpiTableInfo == NULL) ||
      (Length < sizeof (EFI_ACPI_DESCRIPTION_HEADER))
      )
  {
    return EFI_INVALID_PARAMETER;
  }

  Status = SetAcpiOemInfo (
             CfgMgrProtocol,
             AcpiTableInfo,
             Generator,
             Generator->AcpiTableSignature,
             AcpiHeader
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  // UINT32  Signature
  AcpiHeader->Signature = Generator->AcpiTableSignature;
  // UINT32  Length
  AcpiHeader->Length = Length;
  // UINT8   Revision
  AcpiHeader->Revision = AcpiTableInfo->AcpiTableRevision;
  // UINT8   Checksum
  AcpiHeader->Checksum = 0;

  // UINT32  CreatorId
  AcpiHeader->CreatorId = Generator->CreatorId;
  // UINT32  CreatorRevision
  AcpiHeader->CreatorRevision = Generator->CreatorRevision;

  return EFI_SUCCESS;
}

/** Create an SSDT definition block with the OEM information for this table.

  @param [in]  CfgMgrProtocol  Supplies an omitted OEM ID or OEM revision.
                               May be NULL when both are set in AcpiTableInfo.
  @param [in]  Generator       Supplies an optional four-byte TableId prefix and
                               the signature if AcpiTableInfo omits it.
                               May be NULL if the table ID or signature is set.
  @param [in]  AcpiTableInfo   Platform information for this table.
  @param [out] RootNode        On success, the root node of the SSDT.

  @retval EFI_SUCCESS            The SSDT root node was created.
  @retval EFI_INVALID_PARAMETER  A required parameter or fallback is missing.
  @retval EFI_OUT_OF_RESOURCES   The root node could not be allocated.
  @return                        An error returned by GetCgfMgrInfo ().
**/
EFI_STATUS
EFIAPI
AddSsdtAcpiHeader (
  IN      CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  CfgMgrProtocol OPTIONAL,
  IN      CONST ACPI_TABLE_GENERATOR                  *CONST  Generator OPTIONAL,
  IN      CONST CM_STD_OBJ_ACPI_TABLE_INFO            *CONST  AcpiTableInfo,
  OUT       AML_ROOT_NODE_HANDLE                              *RootNode
  )
{
  EFI_STATUS                   Status;
  EFI_ACPI_DESCRIPTION_HEADER  Header;
  UINT32                       Signature;

  if ((AcpiTableInfo == NULL) || (RootNode == NULL)) {
    return EFI_INVALID_PARAMETER;
  }

  *RootNode = NULL;
  Signature = AcpiTableInfo->AcpiTableSignature;
  if ((Signature == 0) && (Generator != NULL)) {
    Signature = Generator->AcpiTableSignature;
  }

  Status = SetAcpiOemInfo (CfgMgrProtocol, AcpiTableInfo, Generator, Signature, &Header);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  return AmlCodeGenDefinitionBlock (
           "SSDT",
           (CONST CHAR8 *)Header.OemId,
           (CONST CHAR8 *)&Header.OemTableId,
           Header.OemRevision,
           RootNode
           );
}

/**
  Test and report if a duplicate entry exists in the given array of comparable
  elements.

  @param [in] Array                 Array of elements to test for duplicates.
  @param [in] Count                 Number of elements in Array.
  @param [in] ElementSize           Size of an element in bytes
  @param [in] EqualTestFunction     The function to call to check if any two
                                    elements are equal.

  @retval TRUE                      A duplicate element was found or one of
                                    the input arguments is invalid.
  @retval FALSE                     Every element in Array is unique.
**/
BOOLEAN
EFIAPI
FindDuplicateValue (
  IN  CONST VOID          *Array,
  IN  CONST UINTN         Count,
  IN  CONST UINTN         ElementSize,
  IN        PFN_IS_EQUAL  EqualTestFunction
  )
{
  UINTN  Index1;
  UINTN  Index2;
  UINT8  *Element1;
  UINT8  *Element2;

  if (Array == NULL) {
    DEBUG ((DEBUG_ERROR, "ERROR: FindDuplicateValues: Array is NULL.\n"));
    return TRUE;
  }

  if (ElementSize == 0) {
    DEBUG ((DEBUG_ERROR, "ERROR: FindDuplicateValues: ElementSize is 0.\n"));
    return TRUE;
  }

  if (EqualTestFunction == NULL) {
    DEBUG ((
      DEBUG_ERROR,
      "ERROR: FindDuplicateValues: EqualTestFunction is NULL.\n"
      ));
    return TRUE;
  }

  if (Count < 2) {
    return FALSE;
  }

  for (Index1 = 0; Index1 < Count - 1; Index1++) {
    for (Index2 = Index1 + 1; Index2 < Count; Index2++) {
      Element1 = (UINT8 *)Array + (Index1 * ElementSize);
      Element2 = (UINT8 *)Array + (Index2 * ElementSize);

      if (EqualTestFunction (Element1, Element2, Index1, Index2)) {
        return TRUE;
      }
    }
  }

  return FALSE;
}
