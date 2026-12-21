/** @file
  SMBIOS Type 46 String Property Table Generator.

  Copyright (c) 2026, Arm Limited. All rights reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Library/BaseLib.h>
#include <Library/DebugLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/SmbiosStringTableLib.h>

#include <ConfigurationManagerObject.h>
#include <ConfigurationManagerHelper.h>
#include <Protocol/ConfigurationManagerProtocol.h>
#include <Protocol/DynamicTableFactoryProtocol.h>
#include <IndustryStandard/SmBios.h>

/** SMBIOS Type 46 String Property Generator

  The following Configuration Manager object is required by this generator:
  - EArchCommonObjStringPropertyInfo

  Each object generates one Type 46 record. The platform supplies the
  property value as a null-terminated UTF-8 string.
*/

/** Retrieve the String Property objects from the Configuration Manager.
*/
GET_OBJECT_LIST (
  EObjNameSpaceArchCommon,
  EArchCommonObjStringPropertyInfo,
  CM_ARCH_COMMON_STRING_PROPERTY_INFO
  );

/** Validate the platform-supplied String Property object.

  @param [in] StringPropertyInfo  String Property CM object.

  @retval EFI_SUCCESS            The object is valid.
  @retval EFI_INVALID_PARAMETER  The object contains invalid data.
**/
STATIC
EFI_STATUS
ValidateSmbiosType46Info (
  IN CONST CM_ARCH_COMMON_STRING_PROPERTY_INFO  *StringPropertyInfo
  )
{
  UINTN  StringLength;

  if (StringPropertyInfo == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if ((StringPropertyInfo->StringPropertyId != StringPropertyIdDevicePath) &&
      (StringPropertyInfo->StringPropertyId < StringPropertyIdBiosVendor))
  {
    DEBUG ((
      DEBUG_ERROR,
      "%a: Reserved String Property ID 0x%x\n",
      __func__,
      StringPropertyInfo->StringPropertyId
      ));
    return EFI_INVALID_PARAMETER;
  }

  StringLength = AsciiStrnLenS (
                   StringPropertyInfo->PropertyString,
                   SMBIOS_MAX_STRING_SIZE
                   );
  if ((StringLength == 0) || (StringLength == SMBIOS_MAX_STRING_SIZE)) {
    DEBUG ((DEBUG_ERROR, "%a: Property string is empty or not terminated\n", __func__));
    return EFI_INVALID_PARAMETER;
  }

  return EFI_SUCCESS;
}

/** Resolve the parent SMBIOS handle for a String Property object.

  @param [in]  TableFactoryProtocol  Pointer to the SMBIOS table factory protocol.
  @param [in]  StringPropertyInfo    String Property CM object.
  @param [out] ParentHandle          Handle of the parent SMBIOS structure.

  @retval EFI_SUCCESS            The parent record was found.
  @retval EFI_INVALID_PARAMETER  The parent reference is invalid.
  @retval EFI_NOT_FOUND          The parent record was not found.
**/
STATIC
EFI_STATUS
GetSmbiosType46ParentHandle (
  IN  CONST EDKII_DYNAMIC_TABLE_FACTORY_PROTOCOL  *TableFactoryProtocol,
  IN  CONST CM_ARCH_COMMON_STRING_PROPERTY_INFO   *StringPropertyInfo,
  OUT       SMBIOS_HANDLE                         *ParentHandle
  )
{
  SMBIOS_HANDLE_MAP  *HandleMap;

  if ((TableFactoryProtocol == NULL) ||
      (StringPropertyInfo == NULL) ||
      (ParentHandle == NULL))
  {
    return EFI_INVALID_PARAMETER;
  }

  if (StringPropertyInfo->ReferencedObjectToken == CM_NULL_TOKEN) {
    DEBUG ((DEBUG_ERROR, "%a: Parent object token is null\n", __func__));
    return EFI_INVALID_PARAMETER;
  }

  HandleMap = TableFactoryProtocol->GetSmbiosHandle (StringPropertyInfo->ReferencedObjectToken);
  if (HandleMap == NULL) {
    DEBUG ((DEBUG_ERROR, "%a: Parent SMBIOS record was not found\n", __func__));
    return EFI_NOT_FOUND;
  }

  if (HandleMap->SmbiosGeneratorId != StringPropertyInfo->ReferencedTableGeneratorId) {
    DEBUG ((DEBUG_ERROR, "%a: Parent generator ID does not match the object token\n", __func__));
    return EFI_INVALID_PARAMETER;
  }

  if (HandleMap->SmbiosTblHandle >= SMBIOS_HANDLE_RESERVED_BEGIN) {
    DEBUG ((DEBUG_ERROR, "%a: Invalid parent SMBIOS handle\n", __func__));
    return EFI_INVALID_PARAMETER;
  }

  *ParentHandle = HandleMap->SmbiosTblHandle;

  return EFI_SUCCESS;
}

/** Build SMBIOS Type 46 String Property records.

  @param [in]  This                  Pointer to the SMBIOS table generator.
  @param [in]  TableFactoryProtocol  Pointer to the SMBIOS table factory protocol.
  @param [in]  SmbiosTableInfo       Pointer to the SMBIOS table information.
  @param [in]  CfgMgrProtocol        Pointer to the Configuration Manager
                                     Protocol interface.
  @param [out] Table                 Pointer to the generated SMBIOS tables.
  @param [out] CmObjectToken         Pointer to the CM object tokens.
  @param [out] TableCount            Number of generated SMBIOS tables.

  @retval EFI_SUCCESS            Tables generated successfully.
  @retval EFI_INVALID_PARAMETER  A parameter or CM object is invalid.
  @retval EFI_NOT_FOUND          Required CM data or a parent record is missing.
  @retval EFI_OUT_OF_RESOURCES   Memory allocation failed.
  @retval Others                 Error returned by the Configuration Manager.
**/
STATIC
EFI_STATUS
EFIAPI
BuildSmbiosType46TableEx (
  IN  CONST SMBIOS_TABLE_GENERATOR                         *This,
  IN  CONST EDKII_DYNAMIC_TABLE_FACTORY_PROTOCOL   *CONST  TableFactoryProtocol,
  IN        CM_STD_OBJ_SMBIOS_TABLE_INFO           *CONST  SmbiosTableInfo,
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL   *CONST  CfgMgrProtocol,
  OUT       SMBIOS_STRUCTURE                               ***Table,
  OUT       CM_OBJECT_TOKEN                                **CmObjectToken,
  OUT       UINTN                                  *CONST  TableCount
  )
{
  EFI_STATUS                           Status;
  CM_ARCH_COMMON_STRING_PROPERTY_INFO  *StringPropertyInfo;
  UINT32                               StringPropertyCount;
  SMBIOS_STRUCTURE                     **TableList;
  SMBIOS_TABLE_TYPE46                  *SmbiosRecord;
  SMBIOS_HANDLE                        ParentHandle;
  SMBIOS_TABLE_STRING                  PropertyStringRef;
  STRING_TABLE                         StrTable;
  BOOLEAN                              StringTableInitialized;
  UINTN                                Index;

  if ((This == NULL) || (TableFactoryProtocol == NULL) ||
      (SmbiosTableInfo == NULL) || (CfgMgrProtocol == NULL) ||
      (Table == NULL) || (CmObjectToken == NULL) ||
      (TableCount == NULL))
  {
    return EFI_INVALID_PARAMETER;
  }

  *Table         = NULL;
  *CmObjectToken = NULL;
  *TableCount    = 0;

  if ((SmbiosTableInfo->TableGeneratorId != This->GeneratorID) ||
      (SmbiosTableInfo->TableType != This->Type))
  {
    return EFI_INVALID_PARAMETER;
  }

  TableList              = NULL;
  SmbiosRecord           = NULL;
  StringTableInitialized = FALSE;

  Status = GetEArchCommonObjStringPropertyInfo (
             CfgMgrProtocol,
             CM_NULL_TOKEN,
             &StringPropertyInfo,
             &StringPropertyCount
             );
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "%a: Failed to get String Property objects: %r\n", __func__, Status));
    return Status;
  }

  if (StringPropertyCount == 0) {
    return EFI_NOT_FOUND;
  }

  if ((StringPropertyInfo == NULL) ||
      (StringPropertyCount > (MAX_UINT32 / sizeof (*TableList))))
  {
    DEBUG ((DEBUG_ERROR, "%a: Invalid String Property object list\n", __func__));
    return EFI_INVALID_PARAMETER;
  }

  TableList = AllocateZeroPool (sizeof (*TableList) * StringPropertyCount);
  if (TableList == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  for (Index = 0; Index < StringPropertyCount; Index++) {
    Status = ValidateSmbiosType46Info (&StringPropertyInfo[Index]);
    if (EFI_ERROR (Status)) {
      goto ErrorExit;
    }

    Status = GetSmbiosType46ParentHandle (
               TableFactoryProtocol,
               &StringPropertyInfo[Index],
               &ParentHandle
               );
    if (EFI_ERROR (Status)) {
      goto ErrorExit;
    }

    Status = StringTableInitialize (&StrTable, 1);
    if (EFI_ERROR (Status)) {
      goto ErrorExit;
    }

    StringTableInitialized = TRUE;
    Status                 = StringTableAddString (
                               &StrTable,
                               StringPropertyInfo[Index].PropertyString,
                               &PropertyStringRef
                               );
    if (EFI_ERROR (Status)) {
      goto ErrorExit;
    }

    SmbiosRecord = AllocateSmbiosRecord (
                     sizeof (SMBIOS_TABLE_TYPE46),
                     &StrTable
                     );
    if (SmbiosRecord == NULL) {
      Status = EFI_OUT_OF_RESOURCES;
      goto ErrorExit;
    }

    SmbiosRecord->Hdr.Type            = SMBIOS_TYPE_STRING_PROPERTY_INFORMATION;
    SmbiosRecord->Hdr.Length          = sizeof (SMBIOS_TABLE_TYPE46);
    SmbiosRecord->Hdr.Handle          = SMBIOS_HANDLE_PI_RESERVED;
    SmbiosRecord->StringPropertyId    = StringPropertyInfo[Index].StringPropertyId;
    SmbiosRecord->StringPropertyValue = PropertyStringRef;
    WriteUnaligned16 (&SmbiosRecord->ParentHandle, ParentHandle);

    Status = StringTablePublishStringSet (
               &StrTable,
               (CHAR8 *)SmbiosRecord + sizeof (SMBIOS_TABLE_TYPE46),
               StringTableGetStringSetSize (&StrTable)
               );
    StringTableFree (&StrTable);
    StringTableInitialized = FALSE;
    if (EFI_ERROR (Status)) {
      goto ErrorExit;
    }

    TableList[Index] = (SMBIOS_STRUCTURE *)SmbiosRecord;
    SmbiosRecord     = NULL;
  }

  // Type 46 CM objects have no self-token to map back to generated handles.
  *Table      = TableList;
  *TableCount = StringPropertyCount;
  return EFI_SUCCESS;

ErrorExit:
  if (StringTableInitialized) {
    StringTableFree (&StrTable);
  }

  if (SmbiosRecord != NULL) {
    FreePool (SmbiosRecord);
  }

  for (Index = 0; Index < StringPropertyCount; Index++) {
    if (TableList[Index] != NULL) {
      FreePool (TableList[Index]);
    }
  }

  FreePool (TableList);
  return Status;
}

/** Free resources allocated for SMBIOS Type 46 records.

  @param [in] This                  Pointer to the SMBIOS table generator.
  @param [in] TableFactoryProtocol  Pointer to the SMBIOS table factory protocol.
  @param [in] SmbiosTableInfo       Pointer to the SMBIOS table information.
  @param [in] CfgMgrProtocol        Pointer to the Configuration Manager
                                    Protocol interface.
  @param [in] Table                 Pointer to the SMBIOS table list.
  @param [in] CmObjectToken         Pointer to the CM object token list.
  @param [in] TableCount            Number of generated SMBIOS tables.

  @retval EFI_SUCCESS            Resources freed successfully.
  @retval EFI_INVALID_PARAMETER  A parameter is invalid.
**/
STATIC
EFI_STATUS
EFIAPI
FreeSmbiosType46TableEx (
  IN  CONST SMBIOS_TABLE_GENERATOR                        *CONST   This,
  IN  CONST EDKII_DYNAMIC_TABLE_FACTORY_PROTOCOL          *CONST   TableFactoryProtocol,
  IN  CONST CM_STD_OBJ_SMBIOS_TABLE_INFO                  *CONST   SmbiosTableInfo,
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL          *CONST   CfgMgrProtocol,
  IN        SMBIOS_STRUCTURE                             ***CONST  Table,
  IN        CM_OBJECT_TOKEN                                        **CmObjectToken,
  IN  CONST UINTN                                                  TableCount
  )
{
  UINTN  Index;

  if ((This == NULL) || (TableFactoryProtocol == NULL) ||
      (SmbiosTableInfo == NULL) || (CfgMgrProtocol == NULL) ||
      (Table == NULL) || (CmObjectToken == NULL) ||
      (SmbiosTableInfo->TableGeneratorId != This->GeneratorID))
  {
    return EFI_INVALID_PARAMETER;
  }

  if (*Table != NULL) {
    for (Index = 0; Index < TableCount; Index++) {
      if ((*Table)[Index] != NULL) {
        FreePool ((*Table)[Index]);
      }
    }

    FreePool (*Table);
    *Table = NULL;
  }

  if (*CmObjectToken != NULL) {
    FreePool (*CmObjectToken);
    *CmObjectToken = NULL;
  }

  return EFI_SUCCESS;
}

/** The SMBIOS Type 46 table generator.
**/
STATIC CONST SMBIOS_TABLE_GENERATOR  SmbiosType46Generator = {
  CREATE_STD_SMBIOS_TABLE_GEN_ID (EStdSmbiosTableIdType46),
  L"SMBIOS.TYPE46.GENERATOR",
  SMBIOS_TYPE_STRING_PROPERTY_INFORMATION,
  NULL,
  NULL,
  BuildSmbiosType46TableEx,
  FreeSmbiosType46TableEx
};

/** Register the SMBIOS Type 46 generator.

  @param [in] ImageHandle  The handle to the image.
  @param [in] SystemTable  Pointer to the System Table.

  @retval EFI_SUCCESS            The generator is registered.
  @retval EFI_INVALID_PARAMETER  A parameter is invalid.
  @retval EFI_ALREADY_STARTED    The generator is already registered.
**/
EFI_STATUS
EFIAPI
SmbiosType46LibConstructor (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;

  Status = RegisterSmbiosTableGenerator (&SmbiosType46Generator);
  DEBUG ((DEBUG_INFO, "SMBIOS Type 46: Register Generator. Status = %r\n", Status));
  ASSERT_EFI_ERROR (Status);

  return Status;
}

/** Deregister the SMBIOS Type 46 generator.

  @param [in] ImageHandle  The handle to the image.
  @param [in] SystemTable  Pointer to the System Table.

  @retval EFI_SUCCESS            The generator is deregistered.
  @retval EFI_INVALID_PARAMETER  A parameter is invalid.
  @retval EFI_NOT_FOUND          The generator is not registered.
**/
EFI_STATUS
EFIAPI
SmbiosType46LibDestructor (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;

  Status = DeregisterSmbiosTableGenerator (&SmbiosType46Generator);
  DEBUG ((DEBUG_INFO, "SMBIOS Type 46: Deregister Generator. Status = %r\n", Status));
  ASSERT_EFI_ERROR (Status);

  return Status;
}
