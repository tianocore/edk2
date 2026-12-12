/** @file
  Configuration Manager for the RISC-V virt platform with dynamically
  generated ACPI tables.

  The hardware description comes from the Device Tree the previous boot
  stage hands over (the FDT HOB): DynamicTablesPkg's FdtHwInfoParserLib turns
  it into Configuration Manager objects (harts and their RINTC/IMSIC, the
  APLIC or PLIC, the timer and ISA string for the RHCT, the cpu-map topology
  for the PPTT and the CPU topology SSDT, the ECAM host bridge for the MCFG and the PCIe SSDT, the
  console UART for the SPCR, whose generator also emits the UART's SSDT
  device). This driver adds the few platform policy
  objects a Device Tree does not carry (the table list, the power management
  profile, a DSDT) and answers the Dynamic Table Manager's queries.

  The same firmware image runs on any machine that provides such a Device
  Tree, and two machines whose Device Trees agree get identical tables.

  Derived from ArmVirtPkg/KvmtoolCfgMgrDxe.

  Copyright (c) 2021 - 2026, Arm Limited. All rights reserved.<BR>
  Copyright (c) Microsoft Corporation.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Glossary:
    - Cm or CM   - Configuration Manager
    - Obj or OBJ - Object
**/

#include <IndustryStandard/MemoryMappedConfigurationSpaceAccessTable.h>
#include <IndustryStandard/SerialPortConsoleRedirectionTable.h>
#include <IndustryStandard/RiscVIoMappingTable.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/DynamicPlatRepoLib.h>
#include <Library/HobLib.h>
#include <Library/HwInfoParserLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PcdLib.h>
#include <Library/TableHelperLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Protocol/AcpiTable.h>
#include <Protocol/ConfigurationManagerProtocol.h>

#include "ConfigurationManager.h"

///
/// The address-space code of a PCI address map entry for I/O space (the
/// "ss" field of a Device Tree PCI "ranges" phys.hi cell: 00 configuration,
/// 01 I/O, 10 32-bit memory, 11 64-bit memory; PCI Bus Binding to IEEE
/// 1275, 2.2.1.1), as FdtHwInfoParserLib stores it.
///
#define CFG_MGR_PCI_SS_IO  1

///
/// The tokens of the I/O-space PCI address maps the parser added; the
/// reference list that follows them leaves them out (BRS AML_010).
///
#define CFG_MGR_MAX_IO_MAPS  8
STATIC CM_OBJECT_TOKEN  mPciIoMapToken[CFG_MGR_MAX_IO_MAPS];
STATIC UINTN            mPciIoMapCount;

STATIC
EDKII_PLATFORM_REPOSITORY_INFO  mRiscVVirtPlatRepositoryInfo = {
  { CONFIGURATION_MANAGER_REVISION, CFG_MGR_OEM_ID },

  {
    {
      EFI_ACPI_6_5_FIXED_ACPI_DESCRIPTION_TABLE_SIGNATURE,
      EFI_ACPI_6_5_FIXED_ACPI_DESCRIPTION_TABLE_REVISION,
      CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdFadt),
      NULL
    },
    {
      EFI_ACPI_6_6_MULTIPLE_APIC_DESCRIPTION_TABLE_SIGNATURE,
      EFI_ACPI_6_6_MULTIPLE_APIC_DESCRIPTION_TABLE_REVISION,
      CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdMadt),
      NULL
    },
    {
      EFI_ACPI_6_6_RISCV_HART_CAPABILITIES_TABLE_SIGNATURE,
      EFI_ACPI_6_6_RHCT_TABLE_REVISION,
      CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdRhct),
      NULL
    },
    {
      EFI_ACPI_6_5_DIFFERENTIATED_SYSTEM_DESCRIPTION_TABLE_SIGNATURE,
      0, // Unused
      CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdDsdt),
      (EFI_ACPI_DESCRIPTION_HEADER *)dsdt_aml_code
    },
    {
      EFI_ACPI_6_5_SERIAL_PORT_CONSOLE_REDIRECTION_TABLE_SIGNATURE,
      EFI_ACPI_SERIAL_PORT_CONSOLE_REDIRECTION_TABLE_REVISION_4,
      CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdSpcr),
      NULL
    },
    {
      EFI_ACPI_6_5_PROCESSOR_PROPERTIES_TOPOLOGY_TABLE_STRUCTURE_SIGNATURE,
      EFI_ACPI_6_5_PROCESSOR_PROPERTIES_TOPOLOGY_TABLE_REVISION,
      CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdPptt),
      NULL
    },
    {
      EFI_ACPI_6_5_SECONDARY_SYSTEM_DESCRIPTION_TABLE_SIGNATURE,
      0, // Unused
      CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdSsdtCpuTopology),
      NULL
    },
    {
      EFI_ACPI_6_5_SECONDARY_SYSTEM_DESCRIPTION_TABLE_SIGNATURE,
      0, // Unused
      CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdSsdtPlicAplic),
      NULL
    },
    // Optional tables: SelectAcpiTables drops those whose hardware is absent.
    {
      EFI_ACPI_6_5_PCI_EXPRESS_MEMORY_MAPPED_CONFIGURATION_SPACE_BASE_ADDRESS_DESCRIPTION_TABLE_SIGNATURE,
      EFI_ACPI_MEMORY_MAPPED_CONFIGURATION_SPACE_ACCESS_TABLE_REVISION,
      CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdMcfg),
      NULL
    },
    {
      EFI_ACPI_6_5_SECONDARY_SYSTEM_DESCRIPTION_TABLE_SIGNATURE,
      0, // Unused
      CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdSsdtPciExpress),
      NULL
    },
    {
      EFI_ACPI_6_6_RIMT_TABLE_SIGNATURE,
      EFI_ACPI_6_6_RIMT_STRUCTURE_VERSION,
      CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdRimt),
      NULL
    },
    {
      EFI_ACPI_6_5_SECONDARY_SYSTEM_DESCRIPTION_TABLE_SIGNATURE,
      0, // Unused
      CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdSsdtRiscVIommu),
      NULL
    },
  },

  PLAT_ACPI_TABLE_COUNT,

  { EFI_ACPI_6_5_PM_PROFILE_ENTERPRISE_SERVER },    // PowerManagement Profile
};

/**
  A helper function for returning the Configuration Manager Objects.

  @param [in]       CmObjectId     The Configuration Manager Object ID.
  @param [in]       Object         Pointer to the Object(s).
  @param [in]       ObjectSize     Total size of the Object(s).
  @param [in]       ObjectCount    Number of Objects.
  @param [in, out]  CmObjectDesc   Pointer to the Configuration Manager Object
                                   descriptor describing the requested Object.

  @retval EFI_SUCCESS           Success.
**/
STATIC
EFI_STATUS
EFIAPI
HandleCmObject (
  IN  CONST CM_OBJECT_ID                CmObjectId,
  IN        VOID                        *Object,
  IN  CONST UINTN                       ObjectSize,
  IN  CONST UINTN                       ObjectCount,
  IN  OUT   CM_OBJ_DESCRIPTOR   *CONST  CmObjectDesc
  )
{
  CmObjectDesc->ObjectId = CmObjectId;
  CmObjectDesc->Size     = ObjectSize;
  CmObjectDesc->Data     = Object;
  CmObjectDesc->Count    = ObjectCount;
  DEBUG ((
    DEBUG_INFO,
    "INFO: CmObjectId = " FMT_CM_OBJECT_ID ", "
                                           "Ptr = 0x%p, Size = %lu, Count = %lu\n",
    CmObjectId,
    CmObjectDesc->Data,
    CmObjectDesc->Size,
    CmObjectDesc->Count
    ));
  return EFI_SUCCESS;
}

/**
  Function pointer called by the parser to add information.

  Callback function that the parser can use to add new
  CmObj. This function must copy the CmObj data and not rely on
  the parser preserving the CmObj memory.
  This function is responsible of the Token allocation.

  @param  [in]  ParserHandle  A handle to the parser instance.
  @param  [in]  Context       A pointer to the caller's context provided in
                              HwInfoParserInit ().
  @param  [in]  CmObjDesc     CM_OBJ_DESCRIPTOR containing the CmObj(s) to add.
  @param  [in]  NewToken      Token for this object. If CM_NULL_TOKEN, then
                              a new token is generated.
  @param  [out] Token         If provided and success, contain the token
                              generated for the CmObj.

  @retval EFI_SUCCESS             The function completed successfully.
  @retval EFI_INVALID_PARAMETER   Invalid parameter.
**/
STATIC
EFI_STATUS
EFIAPI
HwInfoAdd (
  IN        HW_INFO_PARSER_HANDLE  ParserHandle,
  IN        VOID                   *Context,
  IN  CONST CM_OBJ_DESCRIPTOR      *CmObjDesc,
  IN  CONST CM_OBJECT_TOKEN        NewToken,
  OUT       CM_OBJECT_TOKEN        *Token OPTIONAL
  )
{
  EFI_STATUS                                 Status;
  EDKII_PLATFORM_REPOSITORY_INFO             *PlatformRepo;
  CM_OBJ_DESCRIPTOR                          Desc;
  CM_OBJECT_TOKEN                            Added;
  CONST CM_ARCH_COMMON_PCI_ADDRESS_MAP_INFO  *Map;
  CM_ARCH_COMMON_OBJ_REF                     *Refs;
  CM_ARCH_COMMON_OBJ_REF                     *Kept;
  UINT32                                     Index;
  UINTN                                      Io;
  BOOLEAN                                    IsIo;

  if ((ParserHandle == NULL)  ||
      (Context == NULL)       ||
      (CmObjDesc == NULL))
  {
    ASSERT (ParserHandle != NULL);
    ASSERT (Context != NULL);
    ASSERT (CmObjDesc != NULL);
    return EFI_INVALID_PARAMETER;
  }

  PlatformRepo = (EDKII_PLATFORM_REPOSITORY_INFO *)Context;
  CopyMem (&Desc, CmObjDesc, sizeof (Desc));
  Kept = NULL;

  //
  // The processor package node gets its SMBIOS Type 4 fields.
  //
  if ((Desc.ObjectId == CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjProcHierarchyInfo)) &&
      (Desc.Count == 1))
  {
    Desc.Data = (VOID *)RiscVVirtSmbiosPackageNode (
                          PlatformRepo->FdtBase,
                          Desc.Data,
                          ((CM_ARCH_COMMON_PROC_HIERARCHY_INFO *)Desc.Data)->Token
                          );
  }

  //
  // KEY: BRS AML_010 -- a PCIe host bridge _CRS SHOULD NOT carry I/O ranges
  // (RISC-V has no I/O port space). The SSDT PCIe generator walks the
  // EArchCommonObjCmRef list the parser adds after the address maps; the
  // I/O maps stay in the repository but out of that list. The Device Tree
  // keeps its I/O range: the firmware's own PCI host bridge driver reads the
  // Device Tree, not these objects.
  //
  if ((Desc.ObjectId == CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjCmRef)) &&
      (mPciIoMapCount != 0))
  {
    Refs = (CM_ARCH_COMMON_OBJ_REF *)Desc.Data;
    Kept = AllocateCopyPool (Desc.Size, Desc.Data);
    if (Kept == NULL) {
      return EFI_OUT_OF_RESOURCES;
    }

    Desc.Count = 0;
    for (Index = 0; Index < CmObjDesc->Count; Index++) {
      IsIo = FALSE;
      for (Io = 0; Io < mPciIoMapCount; Io++) {
        IsIo = IsIo || (Refs[Index].ReferenceToken == mPciIoMapToken[Io]);
      }

      if (!IsIo) {
        Kept[Desc.Count++] = Refs[Index];
      }
    }

    Desc.Size = Desc.Count * sizeof (CM_ARCH_COMMON_OBJ_REF);
    Desc.Data = Kept;
    if (Desc.Count != CmObjDesc->Count) {
      DEBUG ((
        DEBUG_INFO,
        "RiscVVirtCfgMgr: %u of %u references dropped (I/O-space PCI address maps, BRS AML_010)\n",
        CmObjDesc->Count - Desc.Count,
        CmObjDesc->Count
        ));
    }
  }

  DEBUG_CODE_BEGIN ();
  ParseCmObjDesc (&Desc);
  DEBUG_CODE_END ();

  Status = DynPlatRepoAddObject (
             PlatformRepo->DynamicPlatformRepo,
             &Desc,
             NewToken,
             &Added
             );
  if (Kept != NULL) {
    FreePool (Kept);
  }

  if (EFI_ERROR (Status)) {
    ASSERT_EFI_ERROR (Status);
    return Status;
  }

  if (Token != NULL) {
    *Token = Added;
  }

  if ((Desc.ObjectId == CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjPciAddressMapInfo)) &&
      (Desc.Count == 1))
  {
    Map = (CONST CM_ARCH_COMMON_PCI_ADDRESS_MAP_INFO *)Desc.Data;
    if ((Map->SpaceCode == CFG_MGR_PCI_SS_IO) && (mPciIoMapCount < CFG_MGR_MAX_IO_MAPS)) {
      mPciIoMapToken[mPciIoMapCount++] = Added;
    }
  }

  return Status;
}

/**
  Cleanup the platform configuration repository.

  @param [in]  This        Pointer to the Configuration Manager Protocol.

  @retval EFI_SUCCESS             Success
  @retval EFI_INVALID_PARAMETER   A parameter is invalid.
**/
STATIC
EFI_STATUS
EFIAPI
CleanupPlatformRepository (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  This
  )
{
  EFI_STATUS                      Status;
  EDKII_PLATFORM_REPOSITORY_INFO  *PlatformRepo;

  if (This == NULL) {
    ASSERT (This != NULL);
    return EFI_INVALID_PARAMETER;
  }

  PlatformRepo = This->PlatRepoInfo;

  Status = DynamicPlatRepoShutdown (PlatformRepo->DynamicPlatformRepo);
  if (EFI_ERROR (Status)) {
    ASSERT_EFI_ERROR (Status);
    return Status;
  }

  Status = HwInfoParserShutdown (PlatformRepo->FdtParserHandle);
  if (EFI_ERROR (Status)) {
    ASSERT_EFI_ERROR (Status);
  }

  return Status;
}

/**
  Decide which tables of the table list the platform reports.

  KEY: a table is dropped only when the Device Tree describes none of the
  hardware it is about: MCFG and the PCIe SSDT need an ECAM host bridge
  (EArchCommonObjPciConfigSpaceInfo), the RIMT an IOMMU
  (ERiscVObjRimtIommuInfo), the IOMMU SSDT a platform (non-PCIe) IOMMU.
  Every other table is mandatory.

  @param [in]  PlatformRepo   The platform repository.
**/
STATIC
VOID
SelectAcpiTables (
  IN  EDKII_PLATFORM_REPOSITORY_INFO  *PlatformRepo
  )
{
  CM_OBJ_DESCRIPTOR        CmObjDesc;
  BOOLEAN                  HasPci;
  BOOLEAN                  HasIommu;
  BOOLEAN                  HasPlatformIommu;
  UINT32                   Obj;
  UINT32                   Index;
  UINT32                   Kept;
  ACPI_TABLE_GENERATOR_ID  Id;

  HasPci = !EFI_ERROR (
              DynamicPlatRepoGetObject (
                PlatformRepo->DynamicPlatformRepo,
                CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjPciConfigSpaceInfo),
                CM_NULL_TOKEN,
                &CmObjDesc
                )
              );
  HasIommu = !EFI_ERROR (
                DynamicPlatRepoGetObject (
                  PlatformRepo->DynamicPlatformRepo,
                  CREATE_CM_RISCV_OBJECT_ID (ERiscVObjRimtIommuInfo),
                  CM_NULL_TOKEN,
                  &CmObjDesc
                  )
                );
  HasPlatformIommu = FALSE;
  for (Obj = 0; HasIommu && (Obj < CmObjDesc.Count); Obj++) {
    if ((((CM_RISCV_RIMT_IOMMU_INFO *)CmObjDesc.Data)[Obj].Flags & BIT0) == 0) {
      HasPlatformIommu = TRUE;
    }
  }

  DEBUG ((
    DEBUG_INFO,
    "RiscVVirtCfgMgr: ECAM host bridge %d, IOMMU %d, platform IOMMU %d\n",
    HasPci,
    HasIommu,
    HasPlatformIommu
    ));

  Kept = 0;
  for (Index = 0; Index < ARRAY_SIZE (PlatformRepo->CmAcpiTableList); Index++) {
    Id = PlatformRepo->CmAcpiTableList[Index].TableGeneratorId;
    if (!HasPci &&
        ((Id == CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdMcfg)) ||
         (Id == CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdSsdtPciExpress))))
    {
      continue;
    }

    if (!HasIommu && (Id == CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdRimt))) {
      continue;
    }

    if (!HasPlatformIommu && (Id == CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdSsdtRiscVIommu))) {
      continue;
    }

    PlatformRepo->CmAcpiTableList[Kept++] = PlatformRepo->CmAcpiTableList[Index];
  }

  PlatformRepo->AcpiTableCount = Kept;
}

/**
  Initialize the platform configuration repository.

  @param [in]  This        Pointer to the Configuration Manager Protocol.

  @retval EFI_SUCCESS             Success
  @retval EFI_INVALID_PARAMETER   A parameter is invalid.
  @retval EFI_OUT_OF_RESOURCES    An allocation has failed.
**/
STATIC
EFI_STATUS
EFIAPI
InitializePlatformRepository (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  This
  )
{
  EFI_STATUS                      Status;
  EDKII_PLATFORM_REPOSITORY_INFO  *PlatformRepo;
  VOID                            *Hob;

  if (This == NULL) {
    ASSERT (This != NULL);
    return EFI_INVALID_PARAMETER;
  }

  Hob = GetFirstGuidHob (&gFdtHobGuid);
  if ((Hob == NULL) || (GET_GUID_HOB_DATA_SIZE (Hob) != sizeof (UINT64))) {
    ASSERT (FALSE);
    return EFI_NOT_FOUND;
  }

  PlatformRepo          = This->PlatRepoInfo;
  PlatformRepo->FdtBase = (VOID *)*(UINTN *)GET_GUID_HOB_DATA (Hob);

  Status = DynamicPlatRepoInit (&PlatformRepo->DynamicPlatformRepo);
  if (EFI_ERROR (Status)) {
    ASSERT_EFI_ERROR (Status);
    return Status;
  }

  Status = HwInfoParserInit (
             PlatformRepo->FdtBase,
             PlatformRepo,
             HwInfoAdd,
             &PlatformRepo->FdtParserHandle
             );
  if (EFI_ERROR (Status)) {
    ASSERT_EFI_ERROR (Status);
    goto ErrorHandler;
  }

  Status = HwInfoParse (PlatformRepo->FdtParserHandle);
  if (EFI_ERROR (Status)) {
    ASSERT_EFI_ERROR (Status);
    goto ErrorHandler;
  }

  Status = DynamicPlatRepoFinalise (PlatformRepo->DynamicPlatformRepo);
  if (EFI_ERROR (Status)) {
    ASSERT_EFI_ERROR (Status);
    goto ErrorHandler;
  }

  SelectAcpiTables (PlatformRepo);

  //
  // A Device Tree without harts or memory gets no SMBIOS tables; the ACPI
  // tables do not depend on them.
  //
  Status = RiscVVirtSmbiosInit (PlatformRepo);
  if (EFI_ERROR (Status)) {
    DEBUG ((DEBUG_ERROR, "RiscVVirtCfgMgr: no SMBIOS objects: %r\n", Status));
  }

  return EFI_SUCCESS;

ErrorHandler:
  CleanupPlatformRepository (This);
  return Status;
}

/**
  Return a standard namespace object.

  @param [in]      This        Pointer to the Configuration Manager Protocol.
  @param [in]      CmObjectId  The Configuration Manager Object ID.
  @param [in]      Token       An optional token identifying the object. If
                               unused this must be CM_NULL_TOKEN.
  @param [in, out] CmObject    Pointer to the Configuration Manager Object
                               descriptor describing the requested Object.

  @retval EFI_SUCCESS           Success.
  @retval EFI_INVALID_PARAMETER A parameter is invalid.
  @retval EFI_NOT_FOUND         The required object information is not found.
**/
STATIC
EFI_STATUS
EFIAPI
GetStandardNameSpaceObject (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  This,
  IN  CONST CM_OBJECT_ID                                  CmObjectId,
  IN  CONST CM_OBJECT_TOKEN                               Token OPTIONAL,
  IN  OUT   CM_OBJ_DESCRIPTOR                     *CONST  CmObject
  )
{
  EDKII_PLATFORM_REPOSITORY_INFO  *PlatformRepo;

  PlatformRepo = This->PlatRepoInfo;

  switch (GET_CM_OBJECT_ID (CmObjectId)) {
    case EStdObjCfgMgrInfo:
      return HandleCmObject (
               CmObjectId,
               &PlatformRepo->CmInfo,
               sizeof (PlatformRepo->CmInfo),
               1,
               CmObject
               );

    case EStdObjAcpiTableList:
      return HandleCmObject (
               CmObjectId,
               PlatformRepo->CmAcpiTableList,
               sizeof (PlatformRepo->CmAcpiTableList[0]) * PlatformRepo->AcpiTableCount,
               PlatformRepo->AcpiTableCount,
               CmObject
               );

    default:
      DEBUG ((
        DEBUG_INFO,
        "INFO: CmObjectId " FMT_CM_OBJECT_ID ". Status = %r\n",
        CmObjectId,
        EFI_NOT_FOUND
        ));
      return EFI_NOT_FOUND;
  }
}

/**
  Return an ArchCommon namespace object.

  @param [in]      This        Pointer to the Configuration Manager Protocol.
  @param [in]      CmObjectId  The Configuration Manager Object ID.
  @param [in]      Token       An optional token identifying the object. If
                               unused this must be CM_NULL_TOKEN.
  @param [in, out] CmObject    Pointer to the Configuration Manager Object
                               descriptor describing the requested Object.

  @retval EFI_SUCCESS           Success.
  @retval EFI_INVALID_PARAMETER A parameter is invalid.
  @retval EFI_NOT_FOUND         The required object information is not found.
**/
STATIC
EFI_STATUS
EFIAPI
GetArchCommonNameSpaceObject (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  This,
  IN  CONST CM_OBJECT_ID                                  CmObjectId,
  IN  CONST CM_OBJECT_TOKEN                               Token OPTIONAL,
  IN  OUT   CM_OBJ_DESCRIPTOR                     *CONST  CmObject
  )
{
  EFI_STATUS                      Status;
  EDKII_PLATFORM_REPOSITORY_INFO  *PlatformRepo;

  PlatformRepo = This->PlatRepoInfo;

  switch (GET_CM_OBJECT_ID (CmObjectId)) {
    case EArchCommonObjPowerManagementProfileInfo:
      Status = HandleCmObject (
                 CmObjectId,
                 &PlatformRepo->PmProfileInfo,
                 sizeof (PlatformRepo->PmProfileInfo),
                 1,
                 CmObject
                 );
      break;

    default:
      Status = DynamicPlatRepoGetObject (
                 PlatformRepo->DynamicPlatformRepo,
                 CmObjectId,
                 Token,
                 CmObject
                 );
      break;
  }

  if (Status == EFI_NOT_FOUND) {
    DEBUG ((
      DEBUG_INFO,
      "INFO: CmObjectId " FMT_CM_OBJECT_ID ". Status = %r\n",
      CmObjectId,
      Status
      ));
  } else {
    ASSERT_EFI_ERROR (Status);
  }

  return Status;
}

/**
  Return a RISC-V namespace object: everything here comes from the Device
  Tree (FdtHwInfoParserLib).

  @param [in]      This        Pointer to the Configuration Manager Protocol.
  @param [in]      CmObjectId  The Configuration Manager Object ID.
  @param [in]      Token       An optional token identifying the object. If
                               unused this must be CM_NULL_TOKEN.
  @param [in, out] CmObject    Pointer to the Configuration Manager Object
                               descriptor describing the requested Object.

  @retval EFI_SUCCESS           Success.
  @retval EFI_INVALID_PARAMETER A parameter is invalid.
  @retval EFI_NOT_FOUND         The required object information is not found.
**/
STATIC
EFI_STATUS
EFIAPI
GetRiscVNameSpaceObject (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  This,
  IN  CONST CM_OBJECT_ID                                  CmObjectId,
  IN  CONST CM_OBJECT_TOKEN                               Token OPTIONAL,
  IN  OUT   CM_OBJ_DESCRIPTOR                     *CONST  CmObject
  )
{
  EFI_STATUS                      Status;
  EDKII_PLATFORM_REPOSITORY_INFO  *PlatformRepo;

  PlatformRepo = This->PlatRepoInfo;
  Status       = DynamicPlatRepoGetObject (
                   PlatformRepo->DynamicPlatformRepo,
                   CmObjectId,
                   Token,
                   CmObject
                   );
  if (Status == EFI_NOT_FOUND) {
    DEBUG ((
      DEBUG_INFO,
      "INFO: CmObjectId " FMT_CM_OBJECT_ID ". Status = %r\n",
      CmObjectId,
      Status
      ));
  } else {
    ASSERT_EFI_ERROR (Status);
  }

  return Status;
}

/**
  The GetObject function defines the interface implemented by the
  Configuration Manager Protocol for returning the Configuration
  Manager Objects.

  @param [in]      This        Pointer to the Configuration Manager Protocol.
  @param [in]      CmObjectId  The Configuration Manager Object ID.
  @param [in]      Token       An optional token identifying the object. If
                               unused this must be CM_NULL_TOKEN.
  @param [in, out] CmObject    Pointer to the Configuration Manager Object
                               descriptor describing the requested Object.

  @retval EFI_SUCCESS           Success.
  @retval EFI_INVALID_PARAMETER A parameter is invalid.
  @retval EFI_NOT_FOUND         The required object information is not found.
**/
STATIC
EFI_STATUS
EFIAPI
RiscVVirtPlatformGetObject (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  This,
  IN  CONST CM_OBJECT_ID                                  CmObjectId,
  IN  CONST CM_OBJECT_TOKEN                               Token OPTIONAL,
  IN  OUT   CM_OBJ_DESCRIPTOR                     *CONST  CmObject
  )
{
  EFI_STATUS  Status;

  if ((This == NULL) || (CmObject == NULL)) {
    ASSERT (This != NULL);
    ASSERT (CmObject != NULL);
    return EFI_INVALID_PARAMETER;
  }

  Status = RiscVVirtSmbiosGetObject (CmObjectId, Token, CmObject);
  if (Status != EFI_UNSUPPORTED) {
    return Status;
  }

  switch (GET_CM_NAMESPACE_ID (CmObjectId)) {
    case EObjNameSpaceStandard:
      return GetStandardNameSpaceObject (This, CmObjectId, Token, CmObject);
    case EObjNameSpaceArchCommon:
      return GetArchCommonNameSpaceObject (This, CmObjectId, Token, CmObject);
    case EObjNameSpaceRiscV:
      return GetRiscVNameSpaceObject (This, CmObjectId, Token, CmObject);
    default:
      DEBUG ((
        DEBUG_INFO,
        "INFO: CmObjectId " FMT_CM_OBJECT_ID ". Status = %r\n",
        CmObjectId,
        EFI_NOT_FOUND
        ));
      return EFI_NOT_FOUND;
  }
}

/**
  The SetObject function defines the interface implemented by the
  Configuration Manager Protocol for updating the Configuration
  Manager Objects.

  @param [in]      This        Pointer to the Configuration Manager Protocol.
  @param [in]      CmObjectId  The Configuration Manager Object ID.
  @param [in]      Token       An optional token identifying the object. If
                               unused this must be CM_NULL_TOKEN.
  @param [in]      CmObject    Pointer to the Configuration Manager Object
                               descriptor describing the Object.

  @retval EFI_UNSUPPORTED  This operation is not supported.
**/
STATIC
EFI_STATUS
EFIAPI
RiscVVirtPlatformSetObject (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  This,
  IN  CONST CM_OBJECT_ID                                  CmObjectId,
  IN  CONST CM_OBJECT_TOKEN                               Token OPTIONAL,
  IN        CM_OBJ_DESCRIPTOR                     *CONST  CmObject
  )
{
  return EFI_UNSUPPORTED;
}

//
// A structure describing the configuration manager protocol interface.
//
STATIC
CONST
EDKII_CONFIGURATION_MANAGER_PROTOCOL  mRiscVVirtPlatformConfigManagerProtocol = {
  CREATE_REVISION (1,         0),
  RiscVVirtPlatformGetObject,
  RiscVVirtPlatformSetObject,
  &mRiscVVirtPlatRepositoryInfo
};

/**
  Entrypoint of Configuration Manager Dxe.

  KEY: this driver also makes the ACPI/Device Tree decision that
  OvmfPkg/PlatformHasAcpiDtDxe makes on QEMU from fw_cfg: the platform
  describes itself with ACPI unless PcdForceNoAcpi is set, in which case it
  installs gEdkiiPlatformHasDeviceTreeGuid and no Configuration Manager.

  @param  ImageHandle
  @param  SystemTable

  @retval EFI_SUCCESS
  @retval EFI_LOAD_ERROR
  @retval EFI_OUT_OF_RESOURCES
**/
EFI_STATUS
EFIAPI
ConfigurationManagerDxeInitialize (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;

  if (PcdGetBool (PcdForceNoAcpi)) {
    DEBUG ((DEBUG_INFO, "RiscVVirtCfgMgr: PcdForceNoAcpi, Device Tree only\n"));
    return gBS->InstallProtocolInterface (
                  &ImageHandle,
                  &gEdkiiPlatformHasDeviceTreeGuid,
                  EFI_NATIVE_INTERFACE,
                  NULL
                  );
  }

  Status = InitializePlatformRepository (
             &mRiscVVirtPlatformConfigManagerProtocol
             );
  if (EFI_ERROR (Status)) {
    DEBUG ((
      DEBUG_ERROR,
      "ERROR: Failed to initialize the Platform Configuration Repository." \
      " Status = %r\n",
      Status
      ));
    return Status;
  }

  Status = gBS->InstallMultipleProtocolInterfaces (
                  &ImageHandle,
                  &gEdkiiConfigurationManagerProtocolGuid,
                  (VOID *)&mRiscVVirtPlatformConfigManagerProtocol,
                  &gEdkiiPlatformHasAcpiGuid,
                  NULL,
                  NULL
                  );
  if (EFI_ERROR (Status)) {
    DEBUG ((
      DEBUG_ERROR,
      "ERROR: Failed to install the Configuration Manager Protocol." \
      " Status = %r\n",
      Status
      ));
    CleanupPlatformRepository (&mRiscVVirtPlatformConfigManagerProtocol);
  }

  return Status;
}

/**
  Unload function for this image.

  @param ImageHandle   Handle for the image of this driver.

  @retval EFI_SUCCESS  Driver unloaded successfully.
  @retval other        Driver can not unloaded.
**/
EFI_STATUS
EFIAPI
ConfigurationManagerDxeUnloadImage (
  IN EFI_HANDLE  ImageHandle
  )
{
  return CleanupPlatformRepository (&mRiscVVirtPlatformConfigManagerProtocol);
}
