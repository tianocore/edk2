/** @file
  MPAM Table Generator.

  Copyright (c) 2026, Arm Limited. All rights reserved.

  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Reference(s):
  - ACPI for Memory System Resource Partitioning and Monitoring 3.0,
    Arm DEN0065B
  - ACPI for Memory System Resource Partitioning and Monitoring 3.1,
    Arm DEN0065C
**/

#include <AcpiTableGenerator.h>
#include <ConfigurationManagerHelper.h>
#include <ConfigurationManagerObject.h>
#include <IndustryStandard/Acpi66.h>
#include <IndustryStandard/IoRemappingTable.h>
#include <IndustryStandard/Mpam.h>
#include <Library/BaseMemoryLib.h>
#include <Library/CmObjHelperLib.h>
#include <Library/DebugLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/TableHelperLib.h>
#include <Protocol/ConfigurationManagerProtocol.h>

GET_OBJECT_LIST (
  EObjNameSpaceArm,
  EArmObjMpamMscInfo,
  CM_ARM_MPAM_MSC_INFO
  );

GET_OBJECT_LIST (
  EObjNameSpaceArm,
  EArmObjMpamResourceInfo,
  CM_ARM_MPAM_RESOURCE_INFO
  );

GET_OBJECT_LIST (
  EObjNameSpaceArm,
  EArmObjMpamFunctionalDependency,
  CM_ARM_MPAM_FUNCTIONAL_DEPENDENCY
  );

GET_OBJECT_LIST (
  EObjNameSpaceArchCommon,
  EArchCommonObjPccSubspaceType3Info,
  CM_ARCH_COMMON_PCC_SUBSPACE_TYPE3_INFO
  );

GET_OBJECT_LIST (
  EObjNameSpaceArm,
  EArmObjMpamInterruptInfo,
  CM_ARM_MPAM_INTERRUPT_INFO
  );

GET_OBJECT_LIST (
  EObjNameSpaceArm,
  EArmObjGicCInfo,
  CM_ARM_GICC_INFO
  );

GET_OBJECT_LIST (
  EObjNameSpaceArchCommon,
  EArchCommonObjProcHierarchyInfo,
  CM_ARCH_COMMON_PROC_HIERARCHY_INFO
  );

GET_OBJECT_LIST (
  EObjNameSpaceStandard,
  EStdObjAcpiTableList,
  CM_STD_OBJ_ACPI_TABLE_INFO
  );

GET_OBJECT_LIST (
  EObjNameSpaceArchCommon,
  EArchCommonObjCacheInfo,
  CM_ARCH_COMMON_CACHE_INFO
  );

GET_OBJECT_LIST (
  EObjNameSpaceArchCommon,
  EArchCommonObjMemoryAffinityInfo,
  CM_ARCH_COMMON_MEMORY_AFFINITY_INFO
  );

GET_OBJECT_LIST (
  EObjNameSpaceArchCommon,
  EArchCommonObjMemoryCacheInfo,
  CM_ARCH_COMMON_MEMORY_CACHE_INFO
  );

GET_OBJECT_LIST (
  EObjNameSpaceArm,
  EArmObjSmmuV1SmmuV2,
  CM_ARM_SMMUV1_SMMUV2_NODE
  );

GET_OBJECT_LIST (
  EObjNameSpaceArm,
  EArmObjSmmuV3,
  CM_ARM_SMMUV3_NODE
  );

GET_OBJECT_LIST (
  EObjNameSpaceArchCommon,
  EArchCommonObjGenericInitiatorAffinityInfo,
  CM_ARCH_COMMON_GENERIC_INITIATOR_AFFINITY_INFO
  );

GET_OBJECT_LIST (
  EObjNameSpaceArm,
  EArmObjMpamInterconnectDescriptor,
  CM_ARM_MPAM_INTERCONNECT_DESCRIPTOR
  );

GET_OBJECT_LIST (
  EObjNameSpaceArchCommon,
  EArchCommonObjDeviceHandleAcpi,
  CM_ARCH_COMMON_DEVICE_HANDLE_ACPI
  );

STATIC CONST EFI_GUID  mMpamInterconnectDescriptorTableGuid = {
  0xFE2BD645, 0x033B, 0x49E6,
  { 0x94,     0x79,   0x2E,  0x0B,0x8B, 0x21, 0xD1, 0xCD }
};

#define MPAM_GIC_PPI_FIRST           16
#define MPAM_GIC_PPI_LAST            31
#define MPAM_GIC_EXTENDED_PPI_FIRST  1056
#define MPAM_GIC_EXTENDED_PPI_LAST   1119

/**
  Resolve an optional wired MPAM interrupt and its processor affinity.

  @param [in]  CfgMgrProtocol  Configuration Manager protocol.
  @param [in]  InterruptToken  Token identifying the interrupt, or
                               CM_NULL_TOKEN if absent.
  @param [out] Gsiv            Wired interrupt GSIV, or zero if absent.
  @param [out] Flags           MPAM interrupt flags.
  @param [out] Affinity        Processor or processor-container UID.

  @retval EFI_SUCCESS           The interrupt was resolved.
  @retval EFI_INVALID_PARAMETER The interrupt information is invalid.
  @retval EFI_NOT_FOUND         A required ACPI table is absent.
  @retval Others                Configuration Manager lookup failed.
**/
STATIC
EFI_STATUS
EFIAPI
GetMpamWiredInterrupt (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST   CfgMgrProtocol,
  IN  CONST CM_OBJECT_TOKEN                                InterruptToken,
  OUT       UINT32                                 *CONST  Gsiv,
  OUT       UINT32                                 *CONST  Flags,
  OUT       UINT32                                 *CONST  Affinity
  )
{
  EFI_STATUS                          Status;
  CM_ARM_MPAM_INTERRUPT_INFO          *InterruptInfo;
  CM_ARM_GICC_INFO                    *GicCInfo;
  CM_ARCH_COMMON_PROC_HIERARCHY_INFO  *ProcHierarchyInfo;
  UINT32                              InterruptCount;
  UINT32                              AffinityCount;

  if ((CfgMgrProtocol == NULL) || (Gsiv == NULL) ||
      (Flags == NULL) || (Affinity == NULL))
  {
    return EFI_INVALID_PARAMETER;
  }

  *Gsiv     = 0;
  *Flags    = 0;
  *Affinity = 0;
  if (InterruptToken == CM_NULL_TOKEN) {
    return EFI_SUCCESS;
  }

  Status = GetEArmObjMpamInterruptInfo (
             CfgMgrProtocol,
             InterruptToken,
             &InterruptInfo,
             &InterruptCount
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  if ((InterruptInfo == NULL) || (InterruptCount != 1) ||
      (InterruptInfo->Gsiv == 0) ||
      (InterruptInfo->EdgeTriggered > TRUE) ||
      (InterruptInfo->ProcessorContainerAffinity > TRUE))
  {
    return EFI_INVALID_PARAMETER;
  }

  *Gsiv = InterruptInfo->Gsiv;
  if (InterruptInfo->EdgeTriggered) {
    *Flags = EFI_ACPI_MPAM_INTERRUPT_EDGE_TRIGGERED <<
             EFI_ACPI_MPAM_INTERRUPT_MODE_SHIFT;
  }

  if (InterruptInfo->AffinityToken == CM_NULL_TOKEN) {
    if (InterruptInfo->ProcessorContainerAffinity != FALSE) {
      return EFI_INVALID_PARAMETER;
    }

    return EFI_SUCCESS;
  }

  // MPAM interrupt affinity is valid only for a PPI.
  if (((*Gsiv < MPAM_GIC_PPI_FIRST) ||
       (*Gsiv > MPAM_GIC_PPI_LAST)) &&
      ((*Gsiv < MPAM_GIC_EXTENDED_PPI_FIRST) ||
       (*Gsiv > MPAM_GIC_EXTENDED_PPI_LAST)))
  {
    return EFI_INVALID_PARAMETER;
  }

  if (InterruptInfo->ProcessorContainerAffinity) {
    if (!CheckAcpiTablePresent (
           CfgMgrProtocol,
           EStdAcpiTableIdSsdtCpuTopology,
           NULL
           ))
    {
      return EFI_NOT_FOUND;
    }

    Status = GetEArchCommonObjProcHierarchyInfo (
               CfgMgrProtocol,
               InterruptInfo->AffinityToken,
               &ProcHierarchyInfo,
               &AffinityCount
               );
    if (EFI_ERROR (Status)) {
      return Status;
    }

    if ((ProcHierarchyInfo == NULL) || (AffinityCount != 1) ||
        (ProcHierarchyInfo->AcpiIdObjectToken != CM_NULL_TOKEN) ||
        ((ProcHierarchyInfo->Flags & BIT3) != 0) ||
        !ProcHierarchyInfo->OverrideNameUidEnabled)
    {
      return EFI_INVALID_PARAMETER;
    }

    *Affinity = ProcHierarchyInfo->OverrideUid;
    *Flags   |= EFI_ACPI_MPAM_INTERRUPT_PROCESSOR_CONTAINER_AFFINITY <<
                EFI_ACPI_MPAM_INTERRUPT_AFFINITY_TYPE_SHIFT;
  } else {
    if (!CheckAcpiTablePresent (CfgMgrProtocol, EStdAcpiTableIdMadt, NULL)) {
      return EFI_NOT_FOUND;
    }

    Status = GetEArmObjGicCInfo (
               CfgMgrProtocol,
               InterruptInfo->AffinityToken,
               &GicCInfo,
               &AffinityCount
               );
    if (EFI_ERROR (Status)) {
      return Status;
    }

    if ((GicCInfo == NULL) || (AffinityCount != 1)) {
      return EFI_INVALID_PARAMETER;
    }

    *Affinity = GicCInfo->AcpiProcessorUid;
  }

  *Flags |= EFI_ACPI_MPAM_INTERRUPT_AFFINITY_VALID <<
            EFI_ACPI_MPAM_INTERRUPT_AFFINITY_VALID_SHIFT;

  return EFI_SUCCESS;
}

/**
  Resolve an MPAM PCC interface to a PCCT Type 3 subspace ID.

  @param [in]  CfgMgrProtocol   Configuration Manager protocol.
  @param [in]  PccSubspaceToken Token identifying the PCC subspace.
  @param [out] PccSubspaceId    Resolved PCCT subspace ID.

  @retval EFI_SUCCESS           The subspace ID was resolved.
  @retval EFI_INVALID_PARAMETER The input or subspace object is invalid.
  @retval EFI_NOT_FOUND         PCCT is absent or the token was not found.
  @retval Others                Configuration Manager lookup failed.
**/
STATIC
EFI_STATUS
EFIAPI
GetMpamPccSubspaceId (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST   CfgMgrProtocol,
  IN  CONST CM_OBJECT_TOKEN                                PccSubspaceToken,
  OUT       UINT8                                  *CONST  PccSubspaceId
  )
{
  EFI_STATUS                              Status;
  CM_ARCH_COMMON_PCC_SUBSPACE_TYPE3_INFO  *PccInfo;
  UINT32                                  PccCount;

  if ((CfgMgrProtocol == NULL) ||
      (PccSubspaceToken == CM_NULL_TOKEN) ||
      (PccSubspaceId == NULL))
  {
    return EFI_INVALID_PARAMETER;
  }

  if (!CheckAcpiTablePresent (CfgMgrProtocol, EStdAcpiTableIdPcct, NULL)) {
    return EFI_NOT_FOUND;
  }

  Status = GetEArchCommonObjPccSubspaceType3Info (
             CfgMgrProtocol,
             PccSubspaceToken,
             &PccInfo,
             &PccCount
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  if ((PccInfo == NULL) || (PccCount != 1) ||
      (PccInfo->GenericPccInfo.Type !=
       EFI_ACPI_6_6_PCCT_SUBSPACE_TYPE_3_EXTENDED_PCC))
  {
    return EFI_INVALID_PARAMETER;
  }

  *PccSubspaceId = PccInfo->GenericPccInfo.SubspaceId;
  return EFI_SUCCESS;
}

/**
  Resolve a processor-cache locator to its PPTT cache ID.

  @param [in]  CfgMgrProtocol  Configuration Manager protocol.
  @param [in]  CacheToken      Token identifying the cache.
  @param [out] CacheId         Resolved PPTT cache ID.

  @retval EFI_SUCCESS           The cache ID was resolved.
  @retval EFI_INVALID_PARAMETER The cache object or input is invalid.
  @retval EFI_NOT_FOUND         PPTT revision 3 or later is not scheduled.
  @retval Others                Configuration Manager lookup failed.
**/
STATIC
EFI_STATUS
EFIAPI
GetMpamCacheId (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST   CfgMgrProtocol,
  IN  CONST CM_OBJECT_TOKEN                                CacheToken,
  OUT       UINT32                                 *CONST  CacheId
  )
{
  EFI_STATUS                  Status;
  CM_STD_OBJ_ACPI_TABLE_INFO  *AcpiTableList;
  CM_ARCH_COMMON_CACHE_INFO   *CacheInfo;
  UINT32                      AcpiTableCount;
  UINT32                      CacheCount;
  UINT32                      Index;

  if ((CfgMgrProtocol == NULL) || (CacheToken == CM_NULL_TOKEN) ||
      (CacheId == NULL))
  {
    return EFI_INVALID_PARAMETER;
  }

  Status = GetEStdObjAcpiTableList (
             CfgMgrProtocol,
             CM_NULL_TOKEN,
             &AcpiTableList,
             &AcpiTableCount
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  for (Index = 0; Index < AcpiTableCount; Index++) {
    if ((AcpiTableList[Index].TableGeneratorId ==
         CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdPptt)) &&
        (AcpiTableList[Index].AcpiTableRevision >=
         EFI_ACPI_6_6_PROCESSOR_PROPERTIES_TOPOLOGY_TABLE_REVISION))
    {
      break;
    }
  }

  if (Index == AcpiTableCount) {
    return EFI_NOT_FOUND;
  }

  Status = GetEArchCommonObjCacheInfo (
             CfgMgrProtocol,
             CacheToken,
             &CacheInfo,
             &CacheCount
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  if ((CacheInfo == NULL) || (CacheCount != 1) ||
      (CacheInfo->CacheId == 0))
  {
    return EFI_INVALID_PARAMETER;
  }

  *CacheId = CacheInfo->CacheId;
  return EFI_SUCCESS;
}

/**
  Resolve a memory locator to an enabled SRAT memory proximity domain.

  @param [in]  CfgMgrProtocol       Configuration Manager protocol.
  @param [in]  ProximityDomainToken Token identifying the proximity domain.
  @param [out] ProximityDomain      Resolved proximity domain ID.

  @retval EFI_SUCCESS           The memory domain was resolved.
  @retval EFI_INVALID_PARAMETER An input is invalid.
  @retval EFI_NOT_FOUND         SRAT or enabled memory for the domain is absent.
  @retval Others                Configuration Manager lookup failed.
**/
STATIC
EFI_STATUS
EFIAPI
GetMpamMemoryProximityDomain (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST   CfgMgrProtocol,
  IN  CONST CM_OBJECT_TOKEN                                ProximityDomainToken,
  OUT       UINT32                                 *CONST  ProximityDomain
  )
{
  EFI_STATUS                           Status;
  CM_ARCH_COMMON_MEMORY_AFFINITY_INFO  *MemoryAffinityInfo;
  UINT32                               MemoryAffinityCount;
  UINT32                               MemoryDomain;
  UINT32                               Index;

  if ((CfgMgrProtocol == NULL) ||
      (ProximityDomainToken == CM_NULL_TOKEN) ||
      (ProximityDomain == NULL))
  {
    return EFI_INVALID_PARAMETER;
  }

  if (!CheckAcpiTablePresent (CfgMgrProtocol, EStdAcpiTableIdSrat, NULL)) {
    return EFI_NOT_FOUND;
  }

  Status = GetProximityDomainId (
             CfgMgrProtocol,
             0,
             ProximityDomainToken,
             ProximityDomain
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = GetEArchCommonObjMemoryAffinityInfo (
             CfgMgrProtocol,
             CM_NULL_TOKEN,
             &MemoryAffinityInfo,
             &MemoryAffinityCount
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  if ((MemoryAffinityInfo == NULL) || (MemoryAffinityCount == 0)) {
    return EFI_NOT_FOUND;
  }

  for (Index = 0; Index < MemoryAffinityCount; Index++) {
    if (((MemoryAffinityInfo[Index].Flags &
          EFI_ACPI_6_6_MEMORY_ENABLED) == 0) ||
        (MemoryAffinityInfo[Index].Length == 0))
    {
      continue;
    }

    Status = GetProximityDomainId (
               CfgMgrProtocol,
               MemoryAffinityInfo[Index].ProximityDomain,
               MemoryAffinityInfo[Index].ProximityDomainToken,
               &MemoryDomain
               );
    if (EFI_ERROR (Status)) {
      return Status;
    }

    if (MemoryDomain == *ProximityDomain) {
      return EFI_SUCCESS;
    }
  }

  return EFI_NOT_FOUND;
}

/**
  Resolve a memory-side cache locator to an HMAT cache level and SRAT domain.

  @param [in]  CfgMgrProtocol  Configuration Manager protocol.
  @param [in]  MemoryCacheToken Token identifying the HMAT cache object.
  @param [out] Level           Memory-side cache level.
  @param [out] Reference       Target memory proximity domain.

  @retval EFI_SUCCESS           The locator was resolved.
  @retval EFI_INVALID_PARAMETER The cache object, input, or domain is invalid.
  @retval EFI_NOT_FOUND         HMAT or enabled SRAT memory is absent.
  @retval Others                Configuration Manager lookup failed.
**/
STATIC
EFI_STATUS
EFIAPI
GetMpamMemoryCacheLocator (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST   CfgMgrProtocol,
  IN  CONST CM_OBJECT_TOKEN                                MemoryCacheToken,
  OUT       UINT8                                  *CONST  Level,
  OUT       UINT32                                 *CONST  Reference
  )
{
  EFI_STATUS                                                           Status;
  CM_ARCH_COMMON_MEMORY_CACHE_INFO                                     *MemoryCacheInfo;
  CM_ARM_GICC_INFO                                                     *GicCInfo;
  EFI_ACPI_6_4_HMAT_STRUCTURE_MEMORY_SIDE_CACHE_INFO_CACHE_ATTRIBUTES  CacheAttributes;
  UINT32                                                               MemoryCacheCount;
  UINT32                                                               GicCCount;
  UINT32                                                               GicCDomain;
  UINT32                                                               Index;

  if ((CfgMgrProtocol == NULL) ||
      (MemoryCacheToken == CM_NULL_TOKEN) ||
      (Level == NULL) ||
      (Reference == NULL))
  {
    return EFI_INVALID_PARAMETER;
  }

  if (!CheckAcpiTablePresent (CfgMgrProtocol, EStdAcpiTableIdHmat, NULL)) {
    return EFI_NOT_FOUND;
  }

  Status = GetEArchCommonObjMemoryCacheInfo (
             CfgMgrProtocol,
             MemoryCacheToken,
             &MemoryCacheInfo,
             &MemoryCacheCount
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  if ((MemoryCacheInfo == NULL) || (MemoryCacheCount != 1) ||
      (MemoryCacheInfo->MemoryProximityDomain == CM_NULL_TOKEN) ||
      (MemoryCacheInfo->MemorySideCacheSize == 0))
  {
    return EFI_INVALID_PARAMETER;
  }

  CopyMem (
    &CacheAttributes,
    &MemoryCacheInfo->CacheAttributes,
    sizeof (CacheAttributes)
    );
  if ((CacheAttributes.TotalCacheLevels == 0) ||
      (CacheAttributes.TotalCacheLevels > 3) ||
      (CacheAttributes.CacheLevel == 0) ||
      (CacheAttributes.CacheLevel > CacheAttributes.TotalCacheLevels))
  {
    return EFI_INVALID_PARAMETER;
  }

  Status = GetMpamMemoryProximityDomain (
             CfgMgrProtocol,
             MemoryCacheInfo->MemoryProximityDomain,
             Reference
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  // A memory-side cache must not share its NUMA domain with an enabled CPU.
  GicCInfo  = NULL;
  GicCCount = 0;
  Status    = GetEArmObjGicCInfo (
                CfgMgrProtocol,
                CM_NULL_TOKEN,
                &GicCInfo,
                &GicCCount
                );
  if (EFI_ERROR (Status) && (Status != EFI_NOT_FOUND)) {
    return Status;
  }

  if ((GicCInfo == NULL) && (GicCCount != 0)) {
    return EFI_INVALID_PARAMETER;
  }

  for (Index = 0; Index < GicCCount; Index++) {
    if ((GicCInfo[Index].AffinityFlags &
         EFI_ACPI_6_6_GICC_ENABLED) == 0)
    {
      continue;
    }

    Status = GetProximityDomainId (
               CfgMgrProtocol,
               GicCInfo[Index].ProximityDomain,
               GicCInfo[Index].ProximityDomainToken,
               &GicCDomain
               );
    if (EFI_ERROR (Status)) {
      return Status;
    }

    if (GicCDomain == *Reference) {
      return EFI_INVALID_PARAMETER;
    }
  }

  *Level = (UINT8)CacheAttributes.CacheLevel;
  return EFI_SUCCESS;
}

/**
  Resolve an SMMU locator to its IORT node identifier.

  @param [in]  CfgMgrProtocol  Configuration Manager protocol.
  @param [in]  SmmuToken       Token identifying an SMMU node.
  @param [out] SmmuIdentifier  Resolved IORT node identifier.

  @retval EFI_SUCCESS           The SMMU identifier was resolved.
  @retval EFI_INVALID_PARAMETER An input or SMMU token is invalid.
  @retval EFI_NOT_FOUND         Suitable IORT or the SMMU node is absent.
  @retval Others                Configuration Manager lookup failed.
**/
STATIC
EFI_STATUS
EFIAPI
GetMpamSmmuIdentifier (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST   CfgMgrProtocol,
  IN  CONST CM_OBJECT_TOKEN                                SmmuToken,
  OUT       UINT32                                 *CONST  SmmuIdentifier
  )
{
  EFI_STATUS                  Status;
  CM_STD_OBJ_ACPI_TABLE_INFO  *AcpiTableList;
  CM_ARM_SMMUV1_SMMUV2_NODE   *SmmuV1V2Info;
  CM_ARM_SMMUV3_NODE          *SmmuV3Info;
  UINT32                      AcpiTableCount;
  UINT32                      SmmuV1V2Count;
  UINT32                      SmmuV3Count;
  UINT32                      Index;
  BOOLEAN                     Found;

  if ((CfgMgrProtocol == NULL) || (SmmuToken == CM_NULL_TOKEN) ||
      (SmmuIdentifier == NULL))
  {
    return EFI_INVALID_PARAMETER;
  }

  Status = GetEStdObjAcpiTableList (
             CfgMgrProtocol,
             CM_NULL_TOKEN,
             &AcpiTableList,
             &AcpiTableCount
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  for (Index = 0; Index < AcpiTableCount; Index++) {
    if ((AcpiTableList[Index].TableGeneratorId ==
         CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdIort)) &&
        (AcpiTableList[Index].AcpiTableRevision >=
         EFI_ACPI_IO_REMAPPING_TABLE_REVISION_05))
    {
      break;
    }
  }

  if (Index == AcpiTableCount) {
    return EFI_NOT_FOUND;
  }

  SmmuV1V2Info  = NULL;
  SmmuV1V2Count = 0;
  Status        = GetEArmObjSmmuV1SmmuV2 (
                    CfgMgrProtocol,
                    CM_NULL_TOKEN,
                    &SmmuV1V2Info,
                    &SmmuV1V2Count
                    );
  if (EFI_ERROR (Status) && (Status != EFI_NOT_FOUND)) {
    return Status;
  }

  if ((SmmuV1V2Info == NULL) && (SmmuV1V2Count != 0)) {
    return EFI_INVALID_PARAMETER;
  }

  SmmuV3Info  = NULL;
  SmmuV3Count = 0;
  Status      = GetEArmObjSmmuV3 (
                  CfgMgrProtocol,
                  CM_NULL_TOKEN,
                  &SmmuV3Info,
                  &SmmuV3Count
                  );
  if (EFI_ERROR (Status) && (Status != EFI_NOT_FOUND)) {
    return Status;
  }

  if ((SmmuV3Info == NULL) && (SmmuV3Count != 0)) {
    return EFI_INVALID_PARAMETER;
  }

  Found = FALSE;
  for (Index = 0; Index < SmmuV1V2Count; Index++) {
    if (SmmuV1V2Info[Index].Token == SmmuToken) {
      if (Found) {
        return EFI_INVALID_PARAMETER;
      }

      *SmmuIdentifier = SmmuV1V2Info[Index].Identifier;
      Found           = TRUE;
    }
  }

  for (Index = 0; Index < SmmuV3Count; Index++) {
    if (SmmuV3Info[Index].Token == SmmuToken) {
      if (Found) {
        return EFI_INVALID_PARAMETER;
      }

      *SmmuIdentifier = SmmuV3Info[Index].Identifier;
      Found           = TRUE;
    }
  }

  return Found ? EFI_SUCCESS : EFI_NOT_FOUND;
}

/**
  Resolve a NUMA endpoint used by an enabled SRAT affinity entry.

  @param [in]  CfgMgrProtocol       Configuration Manager protocol.
  @param [in]  ProximityDomainToken Token identifying the proximity domain.
  @param [out] ProximityDomain      Resolved proximity domain ID.

  @retval EFI_SUCCESS           The NUMA endpoint was resolved.
  @retval EFI_INVALID_PARAMETER An input is invalid.
  @retval EFI_NOT_FOUND         SRAT or an enabled affinity entry is absent.
  @retval Others                Configuration Manager lookup failed.
**/
STATIC
EFI_STATUS
EFIAPI
GetMpamNumaProximityDomain (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST   CfgMgrProtocol,
  IN  CONST CM_OBJECT_TOKEN                                ProximityDomainToken,
  OUT       UINT32                                 *CONST  ProximityDomain
  )
{
  EFI_STATUS                                      Status;
  CM_ARM_GICC_INFO                                *GicCInfo;
  CM_ARCH_COMMON_GENERIC_INITIATOR_AFFINITY_INFO  *GenericInitiatorInfo;
  UINT32                                          GicCCount;
  UINT32                                          GenericInitiatorCount;
  UINT32                                          AffinityDomain;
  UINT32                                          Index;

  if ((CfgMgrProtocol == NULL) ||
      (ProximityDomainToken == CM_NULL_TOKEN) ||
      (ProximityDomain == NULL))
  {
    return EFI_INVALID_PARAMETER;
  }

  if (!CheckAcpiTablePresent (CfgMgrProtocol, EStdAcpiTableIdSrat, NULL)) {
    return EFI_NOT_FOUND;
  }

  Status = GetProximityDomainId (
             CfgMgrProtocol,
             0,
             ProximityDomainToken,
             ProximityDomain
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = GetMpamMemoryProximityDomain (
             CfgMgrProtocol,
             ProximityDomainToken,
             &AffinityDomain
             );
  if (Status == EFI_SUCCESS) {
    return EFI_SUCCESS;
  }

  if (Status != EFI_NOT_FOUND) {
    return Status;
  }

  GicCInfo  = NULL;
  GicCCount = 0;
  Status    = GetEArmObjGicCInfo (
                CfgMgrProtocol,
                CM_NULL_TOKEN,
                &GicCInfo,
                &GicCCount
                );
  if (EFI_ERROR (Status) && (Status != EFI_NOT_FOUND)) {
    return Status;
  }

  if ((GicCInfo == NULL) && (GicCCount != 0)) {
    return EFI_INVALID_PARAMETER;
  }

  for (Index = 0; Index < GicCCount; Index++) {
    if ((GicCInfo[Index].AffinityFlags &
         EFI_ACPI_6_6_GICC_ENABLED) == 0)
    {
      continue;
    }

    Status = GetProximityDomainId (
               CfgMgrProtocol,
               GicCInfo[Index].ProximityDomain,
               GicCInfo[Index].ProximityDomainToken,
               &AffinityDomain
               );
    if (EFI_ERROR (Status)) {
      return Status;
    }

    if (AffinityDomain == *ProximityDomain) {
      return EFI_SUCCESS;
    }
  }

  GenericInitiatorInfo  = NULL;
  GenericInitiatorCount = 0;
  Status                = GetEArchCommonObjGenericInitiatorAffinityInfo (
                            CfgMgrProtocol,
                            CM_NULL_TOKEN,
                            &GenericInitiatorInfo,
                            &GenericInitiatorCount
                            );
  if (EFI_ERROR (Status) && (Status != EFI_NOT_FOUND)) {
    return Status;
  }

  if ((GenericInitiatorInfo == NULL) && (GenericInitiatorCount != 0)) {
    return EFI_INVALID_PARAMETER;
  }

  for (Index = 0; Index < GenericInitiatorCount; Index++) {
    if ((GenericInitiatorInfo[Index].Flags &
         EFI_ACPI_6_6_GENERIC_INITIATOR_AFFINITY_STRUCTURE_ENABLED) == 0)
    {
      continue;
    }

    Status = GetProximityDomainId (
               CfgMgrProtocol,
               GenericInitiatorInfo[Index].ProximityDomain,
               GenericInitiatorInfo[Index].ProximityDomainToken,
               &AffinityDomain
               );
    if (EFI_ERROR (Status)) {
      return Status;
    }

    if (AffinityDomain == *ProximityDomain) {
      return EFI_SUCCESS;
    }
  }

  return EFI_NOT_FOUND;
}

/**
  Resolve a processor-container token to its explicit ACPI _UID.

  @param [in]  CfgMgrProtocol  Configuration Manager protocol.
  @param [in]  ContainerToken  Token identifying the processor container.
  @param [out] Uid             Processor-container _UID.

  @retval EFI_SUCCESS           The UID was resolved.
  @retval EFI_INVALID_PARAMETER The token does not identify a container with
                                an explicit UID.
  @retval EFI_NOT_FOUND         CPU topology SSDT is not scheduled.
  @retval Others                Configuration Manager lookup failed.
**/
STATIC
EFI_STATUS
EFIAPI
GetMpamProcessorContainerUid (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST   CfgMgrProtocol,
  IN  CONST CM_OBJECT_TOKEN                                ContainerToken,
  OUT       UINT32                                 *CONST  Uid
  )
{
  EFI_STATUS                          Status;
  CM_ARCH_COMMON_PROC_HIERARCHY_INFO  *ProcHierarchyInfo;
  UINT32                              ProcHierarchyCount;

  if ((CfgMgrProtocol == NULL) || (ContainerToken == CM_NULL_TOKEN) ||
      (Uid == NULL))
  {
    return EFI_INVALID_PARAMETER;
  }

  if (!CheckAcpiTablePresent (
         CfgMgrProtocol,
         EStdAcpiTableIdSsdtCpuTopology,
         NULL
         ))
  {
    return EFI_NOT_FOUND;
  }

  Status = GetEArchCommonObjProcHierarchyInfo (
             CfgMgrProtocol,
             ContainerToken,
             &ProcHierarchyInfo,
             &ProcHierarchyCount
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  if ((ProcHierarchyInfo == NULL) || (ProcHierarchyCount != 1) ||
      (ProcHierarchyInfo->Token != ContainerToken) ||
      (ProcHierarchyInfo->AcpiIdObjectToken != CM_NULL_TOKEN) ||
      ((ProcHierarchyInfo->Flags & BIT3) != 0) ||
      !ProcHierarchyInfo->OverrideNameUidEnabled)
  {
    return EFI_INVALID_PARAMETER;
  }

  *Uid = ProcHierarchyInfo->OverrideUid;
  return EFI_SUCCESS;
}

/**
  Resolve either kind of MPAM interconnect endpoint.

  @param [in]  CfgMgrProtocol  Configuration Manager protocol.
  @param [in]  LinkType        NUMA or PROC link type.
  @param [in]  EndpointToken   Token identifying the endpoint.
  @param [out] EndpointId      Proximity-domain ID or container _UID.

  @retval EFI_SUCCESS           The endpoint was resolved.
  @retval EFI_UNSUPPORTED       The link type is unsupported.
  @retval Others                Endpoint validation or lookup failed.
**/
STATIC
EFI_STATUS
EFIAPI
GetMpamInterconnectEndpointId (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST   CfgMgrProtocol,
  IN        UINT8                                          LinkType,
  IN  CONST CM_OBJECT_TOKEN                                EndpointToken,
  OUT       UINT32                                 *CONST  EndpointId
  )
{
  switch (LinkType) {
    case EFI_ACPI_MPAM_LINK_TYPE_NUMA:
      return GetMpamNumaProximityDomain (
               CfgMgrProtocol,
               EndpointToken,
               EndpointId
               );

    case EFI_ACPI_MPAM_LINK_TYPE_PROC:
      return GetMpamProcessorContainerUid (
               CfgMgrProtocol,
               EndpointToken,
               EndpointId
               );

    default:
      return EFI_UNSUPPORTED;
  }
}

/**
  Resolve an MPAM ACPI device handle to its hardware and unique IDs.

  @param [in]  CfgMgrProtocol  Configuration Manager protocol.
  @param [in]  DeviceToken     Token identifying the ACPI device handle.
  @param [out] Hid             ACPI hardware ID.
  @param [out] Uid             ACPI unique ID.

  @retval EFI_SUCCESS           The device IDs were resolved.
  @retval EFI_INVALID_PARAMETER An input or device handle is invalid.
  @retval Others                Configuration Manager lookup failed.
**/
STATIC
EFI_STATUS
EFIAPI
GetMpamAcpiDeviceId (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST   CfgMgrProtocol,
  IN  CONST CM_OBJECT_TOKEN                                DeviceToken,
  OUT       UINT64                                 *CONST  Hid,
  OUT       UINT32                                 *CONST  Uid
  )
{
  EFI_STATUS                         Status;
  CM_ARCH_COMMON_DEVICE_HANDLE_ACPI  *DeviceHandle;
  UINT32                             DeviceHandleCount;

  if ((CfgMgrProtocol == NULL) || (DeviceToken == CM_NULL_TOKEN) ||
      (Hid == NULL) || (Uid == NULL))
  {
    return EFI_INVALID_PARAMETER;
  }

  Status = GetEArchCommonObjDeviceHandleAcpi (
             CfgMgrProtocol,
             DeviceToken,
             &DeviceHandle,
             &DeviceHandleCount
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  if ((DeviceHandle == NULL) || (DeviceHandleCount != 1) ||
      (DeviceHandle->Hid == 0))
  {
    return EFI_INVALID_PARAMETER;
  }

  *Hid = DeviceHandle->Hid;
  *Uid = DeviceHandle->Uid;
  return EFI_SUCCESS;
}

/**
  Validate the MSCs and resources and calculate the MPAM table size.

  @param [in]  CfgMgrProtocol  Configuration Manager protocol.
  @param [in]  AcpiTableInfo   ACPI table information.
  @param [in]  MscInfo         Array of MSC information objects.
  @param [in]  MscCount        Number of MSCs.
  @param [out] TableSize       Required table size.
  @param [out] TotalResources  Number of resources in the table.

  @retval EFI_SUCCESS           The MSCs were validated.
  @retval EFI_INVALID_PARAMETER The CM data or table size is invalid.
  @retval EFI_UNSUPPORTED       An interface, locator, or link type is unsupported.
  @retval Others                A CM object lookup failed.
**/
STATIC
EFI_STATUS
ValidateAndSizeMpamMscs (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST    CfgMgrProtocol,
  IN  CONST CM_STD_OBJ_ACPI_TABLE_INFO            *CONST    AcpiTableInfo,
  IN  CONST CM_ARM_MPAM_MSC_INFO                    *CONST  MscInfo,
  IN        UINT32                                          MscCount,
  OUT       UINTN                                           *TableSize,
  OUT       UINTN                                           *TotalResources
  )
{
  EFI_STATUS                           Status;
  CM_ARM_MPAM_RESOURCE_INFO            *ResourceInfo;
  CM_ARM_MPAM_FUNCTIONAL_DEPENDENCY    *DependencyInfo;
  CM_ARM_MPAM_INTERCONNECT_DESCRIPTOR  *InterconnectInfo;
  UINT32                               MscIndex;
  UINT32                               ResourceIndex;
  UINT32                               PreviousMsc;
  UINT32                               ResourceCount;
  UINT32                               CacheId;
  UINT32                               ProximityDomain;
  UINT32                               MemoryCacheReference;
  UINT32                               SmmuIdentifier;
  UINT64                               DeviceHid;
  UINT32                               DeviceUid;
  UINT32                               OverflowGsiv;
  UINT32                               OverflowFlags;
  UINT32                               OverflowAffinity;
  UINT32                               ErrorGsiv;
  UINT32                               ErrorFlags;
  UINT32                               ErrorAffinity;
  UINT32                               DependencyCount;
  UINT32                               InterconnectCount;
  UINT32                               SourceId;
  UINT32                               DestinationId;
  UINT32                               PreviousSourceId;
  UINT32                               InterconnectIndex;
  UINT32                               PreviousInterconnectIndex;
  UINTN                                NodeSize;
  UINTN                                Size;
  UINTN                                ResourceTotal;
  UINT32                               PccMscCount;
  UINT8                                PccSubspaceId;
  UINT8                                MemoryCacheLevel;

  Size          = sizeof (EFI_ACPI_DESCRIPTION_HEADER);
  ResourceTotal = 0;
  PccMscCount   = 0;

  // Validate each MSC and calculate its complete serialized size.
  for (MscIndex = 0; MscIndex < MscCount; MscIndex++) {
    for (PreviousMsc = 0; PreviousMsc < MscIndex; PreviousMsc++) {
      if (MscInfo[PreviousMsc].Identifier == MscInfo[MscIndex].Identifier) {
        Status = EFI_INVALID_PARAMETER;
        return Status;
      }
    }

    switch (MscInfo[MscIndex].InterfaceType) {
      case EFI_ACPI_MPAM_INTERFACE_MMIO:
        if ((MscInfo[MscIndex].BaseAddress == 0) ||
            (MscInfo[MscIndex].MmioSize == 0) ||
            (MscInfo[MscIndex].BaseAddress >
             MAX_UINT64 - (MscInfo[MscIndex].MmioSize - 1)) ||
            (MscInfo[MscIndex].PccSubspaceToken != CM_NULL_TOKEN) ||
            (MscInfo[MscIndex].MpamFbIdentifierOffset != 0))
        {
          return EFI_INVALID_PARAMETER;
        }

        break;

      case EFI_ACPI_MPAM_INTERFACE_PCC:
        if ((MscInfo[MscIndex].BaseAddress != 0) ||
            (MscInfo[MscIndex].MmioSize > EFI_ACPI_MPAM_PCC_INTERFACE_ACCESSIBLE) ||
            (MscInfo[MscIndex].PccSubspaceToken == CM_NULL_TOKEN) ||
            ((AcpiTableInfo->AcpiTableRevision ==
              EFI_ACPI_MEMORY_SYSTEM_RESOURCE_PARTITIONING_AND_MONITORING_TABLE_REVISION_2) &&
             (MscInfo[MscIndex].MpamFbIdentifierOffset != 0)) ||
            (MscInfo[MscIndex].MpamFbIdentifierOffset >
             MscInfo[MscIndex].Identifier))
        {
          return EFI_INVALID_PARAMETER;
        }

        Status = GetMpamPccSubspaceId (
                   CfgMgrProtocol,
                   MscInfo[MscIndex].PccSubspaceToken,
                   &PccSubspaceId
                   );
        if (EFI_ERROR (Status)) {
          return Status;
        }

        PccMscCount++;
        break;

      default:
        return EFI_UNSUPPORTED;
    }

    if ((MscInfo[MscIndex].OverflowMsi > TRUE) ||
        (MscInfo[MscIndex].ErrorMsi > TRUE) ||
        (MscInfo[MscIndex].OverflowMsi &&
         (MscInfo[MscIndex].OverflowInterruptToken != CM_NULL_TOKEN)) ||
        (MscInfo[MscIndex].ErrorMsi &&
         (MscInfo[MscIndex].ErrorInterruptToken != CM_NULL_TOKEN)) ||
        ((MscInfo[MscIndex].OverflowMsi ||
          MscInfo[MscIndex].ErrorMsi) &&
         (MscInfo[MscIndex].LinkedDeviceToken == CM_NULL_TOKEN)))
    {
      Status = EFI_INVALID_PARAMETER;
      return Status;
    }

    if (MscInfo[MscIndex].LinkedDeviceToken != CM_NULL_TOKEN) {
      Status = GetMpamAcpiDeviceId (
                 CfgMgrProtocol,
                 MscInfo[MscIndex].LinkedDeviceToken,
                 &DeviceHid,
                 &DeviceUid
                 );
      if (EFI_ERROR (Status)) {
        return Status;
      }
    }

    // MSI has no interrupt number, flags, or affinity in the MPAM table.
    // The required null wired-interrupt token makes all three fields zero.
    Status = GetMpamWiredInterrupt (
               CfgMgrProtocol,
               MscInfo[MscIndex].OverflowInterruptToken,
               &OverflowGsiv,
               &OverflowFlags,
               &OverflowAffinity
               );
    if (EFI_ERROR (Status)) {
      return Status;
    }

    Status = GetMpamWiredInterrupt (
               CfgMgrProtocol,
               MscInfo[MscIndex].ErrorInterruptToken,
               &ErrorGsiv,
               &ErrorFlags,
               &ErrorAffinity
               );
    if (EFI_ERROR (Status)) {
      return Status;
    }

    ResourceInfo  = NULL;
    ResourceCount = 0;
    if (MscInfo[MscIndex].ResourceInfoToken != CM_NULL_TOKEN) {
      Status = GetEArmObjMpamResourceInfo (
                 CfgMgrProtocol,
                 MscInfo[MscIndex].ResourceInfoToken,
                 &ResourceInfo,
                 &ResourceCount
                 );
      if (EFI_ERROR (Status)) {
        return Status;
      }

      if ((ResourceInfo == NULL) || (ResourceCount == 0)) {
        Status = EFI_INVALID_PARAMETER;
        return Status;
      }
    }

    if (ResourceCount >
        (MAX_UINT16 - sizeof (EFI_ACPI_MPAM_MSC_NODE_REVISION_3)) /
        sizeof (EFI_ACPI_MPAM_MSC_RESOURCE))
    {
      Status = EFI_INVALID_PARAMETER;
      return Status;
    }

    NodeSize = sizeof (EFI_ACPI_MPAM_MSC_NODE_REVISION_3) +
               (ResourceCount * sizeof (EFI_ACPI_MPAM_MSC_RESOURCE));

    for (ResourceIndex = 0; ResourceIndex < ResourceCount; ResourceIndex++) {
      switch (ResourceInfo[ResourceIndex].LocatorType) {
        case EFI_ACPI_MPAM_LOCATION_UNKNOWN:
          if ((ResourceInfo[ResourceIndex].LocatorToken != CM_NULL_TOKEN) ||
              (ResourceInfo[ResourceIndex].InterconnectDescriptorToken !=
               CM_NULL_TOKEN))
          {
            Status = EFI_INVALID_PARAMETER;
            return Status;
          }

          break;

        case EFI_ACPI_MPAM_LOCATION_PROCESSOR_CACHE:
          if ((ResourceInfo[ResourceIndex].LocatorToken == CM_NULL_TOKEN) ||
              (ResourceInfo[ResourceIndex].InterconnectDescriptorToken !=
               CM_NULL_TOKEN))
          {
            Status = EFI_INVALID_PARAMETER;
            return Status;
          }

          Status = GetMpamCacheId (
                     CfgMgrProtocol,
                     ResourceInfo[ResourceIndex].LocatorToken,
                     &CacheId
                     );
          if (EFI_ERROR (Status)) {
            return Status;
          }

          break;

        case EFI_ACPI_MPAM_LOCATION_MEMORY:
          if ((ResourceInfo[ResourceIndex].LocatorToken == CM_NULL_TOKEN) ||
              (ResourceInfo[ResourceIndex].InterconnectDescriptorToken !=
               CM_NULL_TOKEN))
          {
            Status = EFI_INVALID_PARAMETER;
            return Status;
          }

          Status = GetMpamMemoryProximityDomain (
                     CfgMgrProtocol,
                     ResourceInfo[ResourceIndex].LocatorToken,
                     &ProximityDomain
                     );
          if (EFI_ERROR (Status)) {
            return Status;
          }

          break;

        case EFI_ACPI_MPAM_LOCATION_MEMORY_CACHE:
          if ((ResourceInfo[ResourceIndex].LocatorToken == CM_NULL_TOKEN) ||
              (ResourceInfo[ResourceIndex].InterconnectDescriptorToken !=
               CM_NULL_TOKEN))
          {
            Status = EFI_INVALID_PARAMETER;
            return Status;
          }

          Status = GetMpamMemoryCacheLocator (
                     CfgMgrProtocol,
                     ResourceInfo[ResourceIndex].LocatorToken,
                     &MemoryCacheLevel,
                     &MemoryCacheReference
                     );
          if (EFI_ERROR (Status)) {
            return Status;
          }

          break;

        case EFI_ACPI_MPAM_LOCATION_SMMU:
          if ((ResourceInfo[ResourceIndex].LocatorToken == CM_NULL_TOKEN) ||
              (ResourceInfo[ResourceIndex].InterconnectDescriptorToken !=
               CM_NULL_TOKEN))
          {
            Status = EFI_INVALID_PARAMETER;
            return Status;
          }

          Status = GetMpamSmmuIdentifier (
                     CfgMgrProtocol,
                     ResourceInfo[ResourceIndex].LocatorToken,
                     &SmmuIdentifier
                     );
          if (EFI_ERROR (Status)) {
            return Status;
          }

          break;

        case EFI_ACPI_MPAM_LOCATION_ACPI_DEVICE:
          if ((ResourceInfo[ResourceIndex].LocatorToken == CM_NULL_TOKEN) ||
              (ResourceInfo[ResourceIndex].InterconnectDescriptorToken !=
               CM_NULL_TOKEN))
          {
            Status = EFI_INVALID_PARAMETER;
            return Status;
          }

          Status = GetMpamAcpiDeviceId (
                     CfgMgrProtocol,
                     ResourceInfo[ResourceIndex].LocatorToken,
                     &DeviceHid,
                     &DeviceUid
                     );
          if (EFI_ERROR (Status)) {
            return Status;
          }

          break;

        case EFI_ACPI_MPAM_LOCATION_INTERCONNECT:
          if ((ResourceInfo[ResourceIndex].LocatorToken != CM_NULL_TOKEN) ||
              (ResourceInfo[ResourceIndex].InterconnectDescriptorToken ==
               CM_NULL_TOKEN))
          {
            Status = EFI_INVALID_PARAMETER;
            return Status;
          }

          Status = GetEArmObjMpamInterconnectDescriptor (
                     CfgMgrProtocol,
                     ResourceInfo[ResourceIndex].InterconnectDescriptorToken,
                     &InterconnectInfo,
                     &InterconnectCount
                     );
          if (EFI_ERROR (Status)) {
            return Status;
          }

          if ((InterconnectInfo == NULL) || (InterconnectCount == 0)) {
            Status = EFI_INVALID_PARAMETER;
            return Status;
          }

          for (InterconnectIndex = 0;
               InterconnectIndex < InterconnectCount;
               InterconnectIndex++)
          {
            if ((InterconnectInfo[InterconnectIndex].SourceToken ==
                 CM_NULL_TOKEN) ||
                (InterconnectInfo[InterconnectIndex].DestinationToken ==
                 CM_NULL_TOKEN))
            {
              Status = EFI_INVALID_PARAMETER;
              return Status;
            }

            Status = GetMpamInterconnectEndpointId (
                       CfgMgrProtocol,
                       InterconnectInfo[InterconnectIndex].LinkType,
                       InterconnectInfo[InterconnectIndex].SourceToken,
                       &SourceId
                       );
            if (EFI_ERROR (Status)) {
              return Status;
            }

            Status = GetMpamInterconnectEndpointId (
                       CfgMgrProtocol,
                       InterconnectInfo[InterconnectIndex].LinkType,
                       InterconnectInfo[InterconnectIndex].DestinationToken,
                       &DestinationId
                       );
            if (EFI_ERROR (Status)) {
              return Status;
            }

            if (SourceId == DestinationId) {
              Status = EFI_INVALID_PARAMETER;
              return Status;
            }

            for (PreviousInterconnectIndex = 0;
                 PreviousInterconnectIndex < InterconnectIndex;
                 PreviousInterconnectIndex++)
            {
              if (InterconnectInfo[PreviousInterconnectIndex].LinkType ==
                  InterconnectInfo[InterconnectIndex].LinkType)
              {
                continue;
              }

              Status = GetMpamInterconnectEndpointId (
                         CfgMgrProtocol,
                         InterconnectInfo[PreviousInterconnectIndex].LinkType,
                         InterconnectInfo[PreviousInterconnectIndex].SourceToken,
                         &PreviousSourceId
                         );
              if (EFI_ERROR (Status)) {
                return Status;
              }

              if (PreviousSourceId == SourceId) {
                Status = EFI_INVALID_PARAMETER;
                return Status;
              }
            }
          }

          break;

        default:
          Status = EFI_UNSUPPORTED;
          return Status;
      }

      if (ResourceInfo[ResourceIndex].FunctionalDependencyToken !=
          CM_NULL_TOKEN)
      {
        Status = GetEArmObjMpamFunctionalDependency (
                   CfgMgrProtocol,
                   ResourceInfo[ResourceIndex].FunctionalDependencyToken,
                   &DependencyInfo,
                   &DependencyCount
                   );
        if (EFI_ERROR (Status)) {
          return Status;
        }

        if ((DependencyInfo == NULL) || (DependencyCount == 0) ||
            (DependencyCount >
             (MAX_UINT16 - NodeSize) /
             sizeof (EFI_ACPI_MPAM_FUNCTIONAL_DEPENDENCY_DESCRIPTOR)))
        {
          Status = EFI_INVALID_PARAMETER;
          return Status;
        }

        NodeSize += DependencyCount *
                    sizeof (EFI_ACPI_MPAM_FUNCTIONAL_DEPENDENCY_DESCRIPTOR);
      }

      if (ResourceInfo[ResourceIndex].LocatorType ==
          EFI_ACPI_MPAM_LOCATION_INTERCONNECT)
      {
        if ((NodeSize >
             MAX_UINT16 -
             sizeof (EFI_ACPI_MPAM_INTERCONNECT_DESCRIPTOR_TABLE)) ||
            (InterconnectCount >
             (MAX_UINT16 - NodeSize -
              sizeof (EFI_ACPI_MPAM_INTERCONNECT_DESCRIPTOR_TABLE)) /
             sizeof (EFI_ACPI_MPAM_INTERCONNECT_DESCRIPTOR)))
        {
          Status = EFI_INVALID_PARAMETER;
          return Status;
        }

        NodeSize += sizeof (EFI_ACPI_MPAM_INTERCONNECT_DESCRIPTOR_TABLE) +
                    (InterconnectCount *
                     sizeof (EFI_ACPI_MPAM_INTERCONNECT_DESCRIPTOR));
      }
    }

    if ((ResourceTotal > MAX_UINT32 - ResourceCount) ||
        (Size > MAX_UINT32 - NodeSize))
    {
      Status = EFI_INVALID_PARAMETER;
      return Status;
    }

    ResourceTotal += ResourceCount;
    Size          += NodeSize;
  }

  // Revision 2 PCC identifiers start at zero and precede MMIO identifiers.
  if (AcpiTableInfo->AcpiTableRevision ==
      EFI_ACPI_MEMORY_SYSTEM_RESOURCE_PARTITIONING_AND_MONITORING_TABLE_REVISION_2)
  {
    for (MscIndex = 0; MscIndex < MscCount; MscIndex++) {
      if (((MscInfo[MscIndex].InterfaceType == EFI_ACPI_MPAM_INTERFACE_PCC) &&
           (MscInfo[MscIndex].Identifier >= PccMscCount)) ||
          ((MscInfo[MscIndex].InterfaceType == EFI_ACPI_MPAM_INTERFACE_MMIO) &&
           (MscInfo[MscIndex].Identifier < PccMscCount)))
      {
        return EFI_INVALID_PARAMETER;
      }
    }
  }

  *TableSize      = Size;
  *TotalResources = ResourceTotal;
  return EFI_SUCCESS;
}

/**
  Validate resource identifiers and functional dependency targets.

  @param [in] CfgMgrProtocol  Configuration Manager protocol.
  @param [in] MscInfo         Array of MSC information objects.
  @param [in] MscCount        Number of MSCs.
  @param [in] TotalResources  Number of resources in the table.

  @retval EFI_SUCCESS           The references were validated.
  @retval EFI_INVALID_PARAMETER A resource identifier or dependency is invalid.
  @retval EFI_OUT_OF_RESOURCES  Memory allocation failed.
  @retval Others                A CM object lookup failed.
**/
STATIC
EFI_STATUS
ValidateMpamResourceReferences (
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST    CfgMgrProtocol,
  IN  CONST CM_ARM_MPAM_MSC_INFO                    *CONST  MscInfo,
  IN        UINT32                                          MscCount,
  IN        UINTN                                           TotalResources
  )
{
  EFI_STATUS                         Status;
  CM_ARM_MPAM_RESOURCE_INFO          *ResourceInfo;
  CM_ARM_MPAM_RESOURCE_INFO          *ProducerInfo;
  CM_ARM_MPAM_FUNCTIONAL_DEPENDENCY  *DependencyInfo;
  UINT32                             *ResourceIds;
  UINT32                             ResourceCount;
  UINT32                             ProducerCount;
  UINT32                             DependencyCount;
  UINT32                             MscIndex;
  UINT32                             ResourceIndex;
  UINT32                             DependencyIndex;
  UINTN                              IdCount;
  UINTN                              IdIndex;
  BOOLEAN                            Found;

  ResourceIds = NULL;
  if (TotalResources != 0) {
    ResourceIds = AllocatePool (TotalResources * sizeof (*ResourceIds));
    if (ResourceIds == NULL) {
      Status = EFI_OUT_OF_RESOURCES;
      goto Exit;
    }
  }

  // Gather and check all resource identifiers before resolving dependencies.
  IdCount = 0;
  for (MscIndex = 0; MscIndex < MscCount; MscIndex++) {
    if (MscInfo[MscIndex].ResourceInfoToken == CM_NULL_TOKEN) {
      continue;
    }

    Status = GetEArmObjMpamResourceInfo (
               CfgMgrProtocol,
               MscInfo[MscIndex].ResourceInfoToken,
               &ResourceInfo,
               &ResourceCount
               );
    if (EFI_ERROR (Status)) {
      goto Exit;
    }

    for (ResourceIndex = 0; ResourceIndex < ResourceCount; ResourceIndex++) {
      for (IdIndex = 0; IdIndex < IdCount; IdIndex++) {
        if (ResourceIds[IdIndex] == ResourceInfo[ResourceIndex].Identifier) {
          Status = EFI_INVALID_PARAMETER;
          goto Exit;
        }
      }

      ResourceIds[IdCount++] = ResourceInfo[ResourceIndex].Identifier;
    }
  }

  // Every dependency must identify a resource present in this MPAM table.
  for (MscIndex = 0; MscIndex < MscCount; MscIndex++) {
    if (MscInfo[MscIndex].ResourceInfoToken == CM_NULL_TOKEN) {
      continue;
    }

    Status = GetEArmObjMpamResourceInfo (
               CfgMgrProtocol,
               MscInfo[MscIndex].ResourceInfoToken,
               &ResourceInfo,
               &ResourceCount
               );
    if (EFI_ERROR (Status)) {
      goto Exit;
    }

    for (ResourceIndex = 0; ResourceIndex < ResourceCount; ResourceIndex++) {
      if (ResourceInfo[ResourceIndex].FunctionalDependencyToken ==
          CM_NULL_TOKEN)
      {
        continue;
      }

      Status = GetEArmObjMpamFunctionalDependency (
                 CfgMgrProtocol,
                 ResourceInfo[ResourceIndex].FunctionalDependencyToken,
                 &DependencyInfo,
                 &DependencyCount
                 );
      if (EFI_ERROR (Status)) {
        goto Exit;
      }

      for (DependencyIndex = 0;
           DependencyIndex < DependencyCount;
           DependencyIndex++)
      {
        if (DependencyInfo[DependencyIndex].ProducerResourceToken ==
            CM_NULL_TOKEN)
        {
          Status = EFI_INVALID_PARAMETER;
          goto Exit;
        }

        Status = GetEArmObjMpamResourceInfo (
                   CfgMgrProtocol,
                   DependencyInfo[DependencyIndex].ProducerResourceToken,
                   &ProducerInfo,
                   &ProducerCount
                   );
        if (EFI_ERROR (Status)) {
          goto Exit;
        }

        if ((ProducerInfo == NULL) || (ProducerCount != 1) ||
            (ProducerInfo->Identifier ==
             ResourceInfo[ResourceIndex].Identifier))
        {
          Status = EFI_INVALID_PARAMETER;
          goto Exit;
        }

        for (IdIndex = 0; IdIndex < ResourceCount; IdIndex++) {
          if (ResourceInfo[IdIndex].Identifier == ProducerInfo->Identifier) {
            Status = EFI_INVALID_PARAMETER;
            goto Exit;
          }
        }

        Found = FALSE;
        for (IdIndex = 0; IdIndex < IdCount; IdIndex++) {
          if (ResourceIds[IdIndex] == ProducerInfo->Identifier) {
            Found = TRUE;
            break;
          }
        }

        if (!Found) {
          Status = EFI_INVALID_PARAMETER;
          goto Exit;
        }
      }
    }
  }

  Status = EFI_SUCCESS;

Exit:
  if (ResourceIds != NULL) {
    FreePool (ResourceIds);
  }

  return Status;
}

/**
  Write all validated MSCs and their resources to the MPAM table.

  @param [in]     CfgMgrProtocol  Configuration Manager protocol.
  @param [in]     AcpiTableInfo   ACPI table information.
  @param [in]     MscInfo         Array of MSC information objects.
  @param [in]     MscCount        Number of MSCs.
  @param [in, out] Cursor         Next free byte in the table.

  @retval EFI_SUCCESS  All MSCs were written.
  @retval Others       A CM object lookup failed.
**/
STATIC
EFI_STATUS
WriteMpamMscs (
  IN      CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST    CfgMgrProtocol,
  IN      CONST CM_STD_OBJ_ACPI_TABLE_INFO            *CONST    AcpiTableInfo,
  IN      CONST CM_ARM_MPAM_MSC_INFO                    *CONST  MscInfo,
  IN            UINT32                                          MscCount,
  IN OUT        UINT8                                           **Cursor
  )
{
  EFI_STATUS                                      Status;
  CM_ARM_MPAM_RESOURCE_INFO                       *ResourceInfo;
  CM_ARM_MPAM_RESOURCE_INFO                       *ProducerInfo;
  CM_ARM_MPAM_FUNCTIONAL_DEPENDENCY               *DependencyInfo;
  CM_ARM_MPAM_INTERCONNECT_DESCRIPTOR             *InterconnectInfo;
  EFI_ACPI_MPAM_MSC_NODE_REVISION_3               *MscNode;
  EFI_ACPI_MPAM_MSC_RESOURCE                      *ResourceNode;
  EFI_ACPI_MPAM_FUNCTIONAL_DEPENDENCY_DESCRIPTOR  *DependencyNode;
  EFI_ACPI_MPAM_INTERCONNECT_DESCRIPTOR_TABLE     *InterconnectTable;
  EFI_ACPI_MPAM_INTERCONNECT_DESCRIPTOR           *InterconnectNode;
  UINT32                                          ResourceCount;
  UINT32                                          CacheId;
  UINT32                                          ProximityDomain;
  UINT32                                          MemoryCacheReference;
  UINT32                                          SmmuIdentifier;
  UINT64                                          DeviceHid;
  UINT32                                          DeviceUid;
  UINT32                                          OverflowGsiv;
  UINT32                                          OverflowFlags;
  UINT32                                          OverflowAffinity;
  UINT32                                          ErrorGsiv;
  UINT32                                          ErrorFlags;
  UINT32                                          ErrorAffinity;
  UINT32                                          ProducerCount;
  UINT32                                          DependencyCount;
  UINT32                                          InterconnectCount;
  UINT32                                          SourceId;
  UINT32                                          DestinationId;
  UINT32                                          InterconnectIndex;
  UINT32                                          MscIndex;
  UINT32                                          ResourceIndex;
  UINT32                                          DependencyIndex;
  UINT8                                           *Next;
  UINT8                                           *NodeStart;
  UINT8                                           *ResourceCursor;
  UINT8                                           *ResourceDataStart;
  UINT8                                           PccSubspaceId;
  UINT8                                           MemoryCacheLevel;

  Next = *Cursor;
  for (MscIndex = 0; MscIndex < MscCount; MscIndex++) {
    NodeStart = Next;
    MscNode   = (EFI_ACPI_MPAM_MSC_NODE_REVISION_3 *)Next;
    Next     += sizeof (*MscNode);

    MscNode->InterfaceType = MscInfo[MscIndex].InterfaceType;
    MscNode->Identifier    = MscInfo[MscIndex].Identifier;
    MscNode->MmioSize      = MscInfo[MscIndex].MmioSize;
    MscNode->MaxNrdyUsec   = MscInfo[MscIndex].MaxNrdyUsec;

    if (MscInfo[MscIndex].InterfaceType == EFI_ACPI_MPAM_INTERFACE_PCC) {
      Status = GetMpamPccSubspaceId (
                 CfgMgrProtocol,
                 MscInfo[MscIndex].PccSubspaceToken,
                 &PccSubspaceId
                 );
      if (EFI_ERROR (Status)) {
        return Status;
      }

      MscNode->BaseAddress = PccSubspaceId;
      if (AcpiTableInfo->AcpiTableRevision ==
          EFI_ACPI_MEMORY_SYSTEM_RESOURCE_PARTITIONING_AND_MONITORING_TABLE_REVISION_3)
      {
        MscNode->MpamFbIdentifierOffset = MscInfo[MscIndex].MpamFbIdentifierOffset;
      }
    } else {
      MscNode->BaseAddress = MscInfo[MscIndex].BaseAddress;
    }

    Status = GetMpamWiredInterrupt (
               CfgMgrProtocol,
               MscInfo[MscIndex].OverflowInterruptToken,
               &OverflowGsiv,
               &OverflowFlags,
               &OverflowAffinity
               );
    if (EFI_ERROR (Status)) {
      return Status;
    }

    Status = GetMpamWiredInterrupt (
               CfgMgrProtocol,
               MscInfo[MscIndex].ErrorInterruptToken,
               &ErrorGsiv,
               &ErrorFlags,
               &ErrorAffinity
               );
    if (EFI_ERROR (Status)) {
      return Status;
    }

    MscNode->OverflowInterrupt         = OverflowGsiv;
    MscNode->OverflowInterruptFlags    = OverflowFlags;
    MscNode->OverflowInterruptAffinity = OverflowAffinity;
    MscNode->ErrorInterrupt            = ErrorGsiv;
    MscNode->ErrorInterruptFlags       = ErrorFlags;
    MscNode->ErrorInterruptAffinity    = ErrorAffinity;

    if (MscInfo[MscIndex].LinkedDeviceToken != CM_NULL_TOKEN) {
      Status = GetMpamAcpiDeviceId (
                 CfgMgrProtocol,
                 MscInfo[MscIndex].LinkedDeviceToken,
                 &DeviceHid,
                 &DeviceUid
                 );
      if (EFI_ERROR (Status)) {
        return Status;
      }

      MscNode->HardwareIdLinkedDevice = DeviceHid;
      MscNode->InstanceIdLinkedDevice = DeviceUid;
    }

    ResourceInfo  = NULL;
    ResourceCount = 0;
    if (MscInfo[MscIndex].ResourceInfoToken != CM_NULL_TOKEN) {
      Status = GetEArmObjMpamResourceInfo (
                 CfgMgrProtocol,
                 MscInfo[MscIndex].ResourceInfoToken,
                 &ResourceInfo,
                 &ResourceCount
                 );
      if (EFI_ERROR (Status)) {
        return Status;
      }
    }

    MscNode->NumResources = ResourceCount;
    for (ResourceIndex = 0; ResourceIndex < ResourceCount; ResourceIndex++) {
      ResourceNode = (EFI_ACPI_MPAM_MSC_RESOURCE *)Next;
      Next        += sizeof (*ResourceNode);

      ResourceNode->Identifier  = ResourceInfo[ResourceIndex].Identifier;
      ResourceNode->RisIndex    = ResourceInfo[ResourceIndex].RisIndex;
      ResourceNode->LocatorType = ResourceInfo[ResourceIndex].LocatorType;

      if (ResourceNode->LocatorType ==
          EFI_ACPI_MPAM_LOCATION_PROCESSOR_CACHE)
      {
        Status = GetMpamCacheId (
                   CfgMgrProtocol,
                   ResourceInfo[ResourceIndex].LocatorToken,
                   &CacheId
                   );
        if (EFI_ERROR (Status)) {
          return Status;
        }

        ResourceNode->Locator.CacheLocator.CacheReference = CacheId;
      } else if (ResourceNode->LocatorType ==
                 EFI_ACPI_MPAM_LOCATION_MEMORY)
      {
        Status = GetMpamMemoryProximityDomain (
                   CfgMgrProtocol,
                   ResourceInfo[ResourceIndex].LocatorToken,
                   &ProximityDomain
                   );
        if (EFI_ERROR (Status)) {
          return Status;
        }

        ResourceNode->Locator.MemoryLocator.ProximityDomain = ProximityDomain;
      } else if (ResourceNode->LocatorType ==
                 EFI_ACPI_MPAM_LOCATION_MEMORY_CACHE)
      {
        Status = GetMpamMemoryCacheLocator (
                   CfgMgrProtocol,
                   ResourceInfo[ResourceIndex].LocatorToken,
                   &MemoryCacheLevel,
                   &MemoryCacheReference
                   );
        if (EFI_ERROR (Status)) {
          return Status;
        }

        ResourceNode->Locator.MemCacheLocator.Level     = MemoryCacheLevel;
        ResourceNode->Locator.MemCacheLocator.Reference = MemoryCacheReference;
      } else if (ResourceNode->LocatorType ==
                 EFI_ACPI_MPAM_LOCATION_SMMU)
      {
        Status = GetMpamSmmuIdentifier (
                   CfgMgrProtocol,
                   ResourceInfo[ResourceIndex].LocatorToken,
                   &SmmuIdentifier
                   );
        if (EFI_ERROR (Status)) {
          return Status;
        }

        ResourceNode->Locator.SmmuLocator.SmmuInterface = SmmuIdentifier;
      } else if (ResourceNode->LocatorType ==
                 EFI_ACPI_MPAM_LOCATION_ACPI_DEVICE)
      {
        Status = GetMpamAcpiDeviceId (
                   CfgMgrProtocol,
                   ResourceInfo[ResourceIndex].LocatorToken,
                   &DeviceHid,
                   &DeviceUid
                   );
        if (EFI_ERROR (Status)) {
          return Status;
        }

        ResourceNode->Locator.AcpiLocator.AcpiHardwareId = DeviceHid;
        ResourceNode->Locator.AcpiLocator.AcpiUniqueId   = DeviceUid;
      }

      if (ResourceInfo[ResourceIndex].FunctionalDependencyToken ==
          CM_NULL_TOKEN)
      {
        continue;
      }

      Status = GetEArmObjMpamFunctionalDependency (
                 CfgMgrProtocol,
                 ResourceInfo[ResourceIndex].FunctionalDependencyToken,
                 &DependencyInfo,
                 &DependencyCount
                 );
      if (EFI_ERROR (Status)) {
        return Status;
      }

      ResourceNode->NumFunctionalDependencies = DependencyCount;
      for (DependencyIndex = 0;
           DependencyIndex < DependencyCount;
           DependencyIndex++)
      {
        Status = GetEArmObjMpamResourceInfo (
                   CfgMgrProtocol,
                   DependencyInfo[DependencyIndex].ProducerResourceToken,
                   &ProducerInfo,
                   &ProducerCount
                   );
        if (EFI_ERROR (Status) || (ProducerCount != 1)) {
          Status = EFI_INVALID_PARAMETER;
          return Status;
        }

        DependencyNode           = (EFI_ACPI_MPAM_FUNCTIONAL_DEPENDENCY_DESCRIPTOR *)Next;
        DependencyNode->Producer = ProducerInfo->Identifier;
        Next                    += sizeof (*DependencyNode);
      }
    }

    // Resource-specific data follows the complete list of resource nodes.
    ResourceCursor    = NodeStart + sizeof (*MscNode);
    ResourceDataStart = Next;
    for (ResourceIndex = 0; ResourceIndex < ResourceCount; ResourceIndex++) {
      ResourceNode    = (EFI_ACPI_MPAM_MSC_RESOURCE *)ResourceCursor;
      ResourceCursor += sizeof (*ResourceNode) +
                        (ResourceNode->NumFunctionalDependencies *
                         sizeof (EFI_ACPI_MPAM_FUNCTIONAL_DEPENDENCY_DESCRIPTOR));

      if (ResourceInfo[ResourceIndex].LocatorType !=
          EFI_ACPI_MPAM_LOCATION_INTERCONNECT)
      {
        continue;
      }

      Status = GetEArmObjMpamInterconnectDescriptor (
                 CfgMgrProtocol,
                 ResourceInfo[ResourceIndex].InterconnectDescriptorToken,
                 &InterconnectInfo,
                 &InterconnectCount
                 );
      if (EFI_ERROR (Status)) {
        return Status;
      }

      ResourceNode->Locator.InterconnectIfcLocator.InterconnectDescTblOff =
        (UINT64)(Next - NodeStart);

      InterconnectTable = (EFI_ACPI_MPAM_INTERCONNECT_DESCRIPTOR_TABLE *)Next;
      CopyMem (
        InterconnectTable->Signature,
        &mMpamInterconnectDescriptorTableGuid,
        sizeof (mMpamInterconnectDescriptorTableGuid)
        );
      InterconnectTable->NumDescriptors = InterconnectCount;
      Next                             += sizeof (*InterconnectTable);

      for (InterconnectIndex = 0;
           InterconnectIndex < InterconnectCount;
           InterconnectIndex++)
      {
        InterconnectNode = (EFI_ACPI_MPAM_INTERCONNECT_DESCRIPTOR *)Next;

        Status = GetMpamInterconnectEndpointId (
                   CfgMgrProtocol,
                   InterconnectInfo[InterconnectIndex].LinkType,
                   InterconnectInfo[InterconnectIndex].SourceToken,
                   &SourceId
                   );
        if (EFI_ERROR (Status)) {
          return Status;
        }

        Status = GetMpamInterconnectEndpointId (
                   CfgMgrProtocol,
                   InterconnectInfo[InterconnectIndex].LinkType,
                   InterconnectInfo[InterconnectIndex].DestinationToken,
                   &DestinationId
                   );
        if (EFI_ERROR (Status)) {
          return Status;
        }

        InterconnectNode->SourceId      = SourceId;
        InterconnectNode->DestinationId = DestinationId;
        InterconnectNode->LinkType      =
          InterconnectInfo[InterconnectIndex].LinkType;
        Next += sizeof (*InterconnectNode);
      }
    }

    if (ResourceCursor != ResourceDataStart) {
      Status = EFI_INVALID_PARAMETER;
      return Status;
    }

    MscNode->Length = (UINT16)(Next - NodeStart);
  }

  *Cursor = Next;
  return EFI_SUCCESS;
}

/**
  Build an MPAM revision 2 or 3 table from MMIO or PCC MSCs with unknown,
  processor-cache, memory, memory-side cache, SMMU, ACPI device, or
  interconnect resource locators.

  @param [in]  This            Pointer to the table generator.
  @param [in]  AcpiTableInfo   Pointer to the ACPI table information.
  @param [in]  CfgMgrProtocol  Pointer to the Configuration Manager protocol.
  @param [out] Table           Pointer to the generated table.

  @retval EFI_SUCCESS           The table was generated.
  @retval EFI_INVALID_PARAMETER The CM data or requested revision is invalid.
  @retval EFI_UNSUPPORTED       An interface, locator, or link type is unsupported.
  @retval EFI_OUT_OF_RESOURCES  Memory allocation failed.
  @retval Others                An object lookup or header operation failed.
**/
STATIC
EFI_STATUS
EFIAPI
BuildMpamTable (
  IN  CONST ACPI_TABLE_GENERATOR                  *CONST  This,
  IN  CONST CM_STD_OBJ_ACPI_TABLE_INFO            *CONST  AcpiTableInfo,
  IN  CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  CfgMgrProtocol,
  OUT       EFI_ACPI_DESCRIPTION_HEADER          **CONST  Table
  )
{
  EFI_STATUS                   Status;
  CM_ARM_MPAM_MSC_INFO         *MscInfo;
  EFI_ACPI_DESCRIPTION_HEADER  *MpamTable;
  UINT32                       MscCount;
  UINTN                        TotalResources;
  UINTN                        TableSize;
  UINT8                        *Cursor;

  if ((This == NULL) || (AcpiTableInfo == NULL) ||
      (CfgMgrProtocol == NULL) || (Table == NULL))
  {
    return EFI_INVALID_PARAMETER;
  }

  *Table    = NULL;
  MpamTable = NULL;

  if ((AcpiTableInfo->TableGeneratorId != This->GeneratorID) ||
      (AcpiTableInfo->AcpiTableSignature != This->AcpiTableSignature) ||
      ((AcpiTableInfo->AcpiTableRevision !=
        EFI_ACPI_MEMORY_SYSTEM_RESOURCE_PARTITIONING_AND_MONITORING_TABLE_REVISION_2) &&
       (AcpiTableInfo->AcpiTableRevision !=
        EFI_ACPI_MEMORY_SYSTEM_RESOURCE_PARTITIONING_AND_MONITORING_TABLE_REVISION_3)))
  {
    return EFI_INVALID_PARAMETER;
  }

  Status = GetEArmObjMpamMscInfo (
             CfgMgrProtocol,
             CM_NULL_TOKEN,
             &MscInfo,
             &MscCount
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  if ((MscInfo == NULL) || (MscCount == 0)) {
    return EFI_INVALID_PARAMETER;
  }

  Status = ValidateAndSizeMpamMscs (
             CfgMgrProtocol,
             AcpiTableInfo,
             MscInfo,
             MscCount,
             &TableSize,
             &TotalResources
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = ValidateMpamResourceReferences (
             CfgMgrProtocol,
             MscInfo,
             MscCount,
             TotalResources
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  MpamTable = AllocateZeroPool (TableSize);
  if (MpamTable == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  Status = AddAcpiHeader (
             CfgMgrProtocol,
             This,
             MpamTable,
             AcpiTableInfo,
             TableSize
             );
  if (EFI_ERROR (Status)) {
    goto Exit;
  }

  Cursor = (UINT8 *)(MpamTable + 1);
  Status = WriteMpamMscs (
             CfgMgrProtocol,
             AcpiTableInfo,
             MscInfo,
             MscCount,
             &Cursor
             );
  if (EFI_ERROR (Status)) {
    goto Exit;
  }

  if (Cursor != ((UINT8 *)MpamTable + TableSize)) {
    Status = EFI_INVALID_PARAMETER;
    goto Exit;
  }

  *Table    = MpamTable;
  MpamTable = NULL;
  Status    = EFI_SUCCESS;

Exit:
  if (MpamTable != NULL) {
    FreePool (MpamTable);
  }

  return Status;
}

/**
  Free a generated MPAM table.

  @param [in]      This            Pointer to the table generator.
  @param [in]      AcpiTableInfo   Pointer to the ACPI table information.
  @param [in]      CfgMgrProtocol  Pointer to the Configuration Manager protocol.
  @param [in, out] Table           Pointer to the generated table.

  @retval EFI_SUCCESS           The table was freed.
  @retval EFI_INVALID_PARAMETER The table pointer is NULL.
**/
STATIC
EFI_STATUS
EFIAPI
FreeMpamTableResources (
  IN      CONST ACPI_TABLE_GENERATOR                  *CONST  This,
  IN      CONST CM_STD_OBJ_ACPI_TABLE_INFO            *CONST  AcpiTableInfo,
  IN      CONST EDKII_CONFIGURATION_MANAGER_PROTOCOL  *CONST  CfgMgrProtocol,
  IN OUT        EFI_ACPI_DESCRIPTION_HEADER          **CONST  Table
  )
{
  if (Table == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (*Table != NULL) {
    FreePool (*Table);
    *Table = NULL;
  }

  return EFI_SUCCESS;
}

#define MPAM_GENERATOR_REVISION  CREATE_REVISION (1, 0)

STATIC CONST ACPI_TABLE_GENERATOR  MpamGenerator = {
  CREATE_STD_ACPI_TABLE_GEN_ID (EStdAcpiTableIdMpam),
  L"ACPI.STD.MPAM.GENERATOR",
  EFI_ACPI_MEMORY_SYSTEM_RESOURCE_PARTITIONING_AND_MONITORING_TABLE_SIGNATURE,
  EFI_ACPI_MEMORY_SYSTEM_RESOURCE_PARTITIONING_AND_MONITORING_TABLE_REVISION_2,
  EFI_ACPI_MEMORY_SYSTEM_RESOURCE_PARTITIONING_AND_MONITORING_TABLE_REVISION_3,
  TABLE_GENERATOR_CREATOR_ID_ARM,
  MPAM_GENERATOR_REVISION,
  BuildMpamTable,
  FreeMpamTableResources,
  NULL,
  NULL
};

/**
  Register the MPAM generator.

  @param [in] ImageHandle  The image handle.
  @param [in] SystemTable  The system table.

  @retval EFI_SUCCESS  The generator was registered.
  @retval Others       Registration failed.
**/
EFI_STATUS
EFIAPI
AcpiMpamLibConstructor (
  IN  EFI_HANDLE        ImageHandle,
  IN  EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;

  Status = RegisterAcpiTableGenerator (&MpamGenerator);
  ASSERT_EFI_ERROR (Status);
  return Status;
}

/**
  Deregister the MPAM generator.

  @param [in] ImageHandle  The image handle.
  @param [in] SystemTable  The system table.

  @retval EFI_SUCCESS  The generator was deregistered.
  @retval Others       Deregistration failed.
**/
EFI_STATUS
EFIAPI
AcpiMpamLibDestructor (
  IN  EFI_HANDLE        ImageHandle,
  IN  EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS  Status;

  Status = DeregisterAcpiTableGenerator (&MpamGenerator);
  ASSERT_EFI_ERROR (Status);
  return Status;
}
