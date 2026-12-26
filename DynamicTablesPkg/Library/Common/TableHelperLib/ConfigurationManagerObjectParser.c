/** @file
  Configuration Manager Object parser.

  Copyright (c) 2021 - 2026, ARM Limited. All rights reserved.<BR>
  Copyright (C) 2024 - 2025 Advanced Micro Devices, Inc. All rights reserved.
  Copyright (c) 2024 - 2026, NVIDIA CORPORATION & AFFILIATES. All rights reserved.<BR>
  Copyright (c) 2026, Loongson Technology Corporation Limited. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include <Library/BaseLib.h>
#include <Library/DebugLib.h>
#include <IndustryStandard/SmBios.h>
#include <ConfigurationManagerObject.h>
#include "ArchCommonNameSpaceObjects.h"
#include "ConfigurationManagerObjectParser.h"

STATIC
VOID
EFIAPI
PrintString (
  CONST CHAR8  *Format,
  UINT8        *Ptr,
  UINT32       Length
  );

STATIC
VOID
EFIAPI
PrintStringPtr (
  CONST CHAR8  *Format,
  UINT8        *Ptr,
  UINT32       Length
  );

STATIC
VOID
EFIAPI
PrintChars (
  CONST CHAR8  *Format,
  UINT8        *Ptr,
  UINT32       Length
  );

STATIC
VOID
EFIAPI
PrintGuid (
  CONST CHAR8  *Format,
  UINT8        *Ptr,
  UINT32       Length
  );

STATIC
VOID
EFIAPI
HexDump (
  CONST CHAR8  *Format,
  UINT8        *Ptr,
  UINT32       Length
  );

/** A parser for EArmObjBootArchInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmBootArchInfoParser[] = {
  { "BootArchFlags", 2, "0x%x", NULL }
};

/** A parser for EArchCommonObjPowerManagementProfileInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonPowerManagementProfileInfoParser[] = {
  { "PowerManagementProfile", 1, "0x%x", NULL }
};

/** A parser for EArmObjGicCInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmGicCInfoParser[] = {
  { "CPUInterfaceNumber",            4,                        "0x%x",   NULL },
  { "AcpiProcessorUid",              4,                        "0x%x",   NULL },
  { "Flags",                         4,                        "0x%x",   NULL },
  { "ParkingProtocolVersion",        4,                        "0x%x",   NULL },
  { "PerformanceInterruptGsiv",      4,                        "0x%x",   NULL },
  { "ParkedAddress",                 8,                        "0x%llx", NULL },
  { "PhysicalBaseAddress",           8,                        "0x%llx", NULL },
  { "GICV",                          8,                        "0x%llx", NULL },
  { "GICH",                          8,                        "0x%llx", NULL },
  { "VGICMaintenanceInterrupt",      4,                        "0x%x",   NULL },
  { "GICRBaseAddress",               8,                        "0x%llx", NULL },
  { "MPIDR",                         8,                        "0x%llx", NULL },
  { "ProcessorPowerEfficiencyClass", 1,                        "0x%x",   NULL },
  { "SpeOverflowInterrupt",          2,                        "0x%x",   NULL },
  { "ProximityDomain",               4,                        "0x%x",   NULL },
  { "ClockDomain",                   4,                        "0x%x",   NULL },
  { "AffinityFlags",                 4,                        "0x%x",   NULL },
  { "CpcToken",                      sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "TRBEInterrupt",                 2,                        "0x%x",   NULL },
  { "EtToken",                       sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "PsdToken",                      sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "ProximityDomainToken",          sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "ClockDomainToken",              sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "IAffId",                        sizeof (UINT16),          "0x%x",   NULL },
  { "IrsToken",                      sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
};

/** A parser for EArmObjGicDInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmGicDInfoParser[] = {
  { "PhysicalBaseAddress", 8, "0x%llx", NULL },
  { "SystemVectorBase",    4, "0x%x",   NULL },
  { "GicVersion",          1, "0x%x",   NULL },
};

/** A parser for EArmObjGicMsiFrameInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmGicMsiFrameInfoParser[] = {
  { "GicMsiFrameId",       4, "0x%x",   NULL },
  { "PhysicalBaseAddress", 8, "0x%llx", NULL },
  { "Flags",               4, "0x%x",   NULL },
  { "SPICount",            2, "0x%x",   NULL },
  { "SPIBase",             2, "0x%x",   NULL }
};

/** A parser for EArmObjGicRedistributorInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmGicRedistInfoParser[] = {
  { "DiscoveryRangeBaseAddress", 8, "0x%llx", NULL },
  { "DiscoveryRangeLength",      4, "0x%x",   NULL }
};

/** A parser for EArmObjGicItsInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmGicItsInfoParser[] = {
  { "GicItsId",             4,                        "0x%x",   NULL },
  { "PhysicalBaseAddress",  8,                        "0x%llx", NULL },
  { "ProximityDomain",      4,                        "0x%x",   NULL },
  { "ProximityDomainToken", sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
};

/** A parser for EArchCommonObjConsolePortInfo,
    EArchCommonObjSerialDebugPortInfo and EArchCommonObjSerialPortInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonSerialPortInfoParser[] = {
  { "BaseAddress",       8, "0x%llx", NULL },
  { "Interrupt",         4, "0x%x",   NULL },
  { "BaudRate",          8, "0x%llx", NULL },
  { "Clock",             4, "0x%x",   NULL },
  { "PortSubtype",       2, "0x%x",   NULL },
  { "BaseAddressLength", 8, "0x%llx", NULL },
  { "AccessSize",        1, "0x%d",   NULL }
};

/** A parser for EArmObjGenericTimerInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmGenericTimerInfoParser[] = {
  { "CounterControlBaseAddress", 8, "0x%llx", NULL },
  { "CounterReadBaseAddress",    8, "0x%llx", NULL },
  { "SecurePL1TimerGSIV",        4, "0x%x",   NULL },
  { "SecurePL1TimerFlags",       4, "0x%x",   NULL },
  { "NonSecurePL1TimerGSIV",     4, "0x%x",   NULL },
  { "NonSecurePL1TimerFlags",    4, "0x%x",   NULL },
  { "VirtualTimerGSIV",          4, "0x%x",   NULL },
  { "VirtualTimerFlags",         4, "0x%x",   NULL },
  { "NonSecurePL2TimerGSIV",     4, "0x%x",   NULL },
  { "NonSecurePL2TimerFlags",    4, "0x%x",   NULL },
  { "VirtualPL2TimerGSIV",       4, "0x%x",   NULL },
  { "VirtualPL2TimerFlags",      4, "0x%x",   NULL }
};

/** A parser for EArmObjPlatformGTBlockInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmGTBlockInfoParser[] = {
  { "GTBlockPhysicalAddress", 8,                        "0x%llx", NULL },
  { "GTBlockTimerFrameCount", 4,                        "0x%x",   NULL },
  { "GTBlockTimerFrameToken", sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL }
};

/** A parser for EArmObjGTBlockTimerFrameInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmGTBlockTimerFrameInfoParser[] = {
  { "FrameNumber",               1, "0x%x",   NULL },
  { "PhysicalAddressCntBase",    8, "0x%llx", NULL },
  { "PhysicalAddressCntEL0Base", 8, "0x%llx", NULL },
  { "PhysicalTimerGSIV",         4, "0x%x",   NULL },
  { "PhysicalTimerFlags",        4, "0x%x",   NULL },
  { "VirtualTimerGSIV",          4, "0x%x",   NULL },
  { "VirtualTimerFlags",         4, "0x%x",   NULL },
  { "CommonFlags",               4, "0x%x",   NULL }
};

/** A parser for EArmObjPlatformGenericWatchdogInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmGenericWatchdogInfoParser[] = {
  { "ControlFrameAddress", 8, "0x%llx", NULL },
  { "RefreshFrameAddress", 8, "0x%llx", NULL },
  { "TimerGSIV",           4, "0x%x",   NULL },
  { "Flags",               4, "0x%x",   NULL }
};

/** A parser for EArchCommonObjPciConfigSpaceInfo or
    EArchCommonObjMcfgPciConfigSpaceInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonPciConfigSpaceInfoParser[] = {
  { "BaseAddress",           8,                        "0x%llx", NULL },
  { "PciSegmentGroupNumber", 2,                        "0x%x",   NULL },
  { "StartBusNumber",        1,                        "0x%x",   NULL },
  { "EndBusNumber",          1,                        "0x%x",   NULL },
  { "AddressMapToken",       sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "InterruptMapToken",     sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "RootPortInfoToken",     sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "ProximityDomainToken",  sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL }
};

/** A parser for EArchCommonObjHypervisorVendorIdentity.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonHypervisorVendorIdentityParser[] = {
  { "HypervisorVendorId", 8, "0x%llx", NULL }
};

/** A parser for EArchCommonObjFixedFeatureFlags.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonFixedFeatureFlagsParser[] = {
  { "Flags", 4, "0x%x", NULL }
};

/** A parser for EArmObjItsGroup.
*/
STATIC CONST CM_OBJ_PARSER  CmArmItsGroupNodeParser[] = {
  { "Token",      sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "ItsIdCount", 4,                        "0x%x", NULL },
  { "ItsIdToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "Identifier", 4,                        "0x%x", NULL },
};

/** A parser for EArmObjNamedComponent.
*/
STATIC CONST CM_OBJ_PARSER  CmArmNamedComponentNodeParser[] = {
  { "Token",             sizeof (CM_OBJECT_TOKEN), "0x%p", NULL           },
  { "IdMappingCount",    4,                        "0x%x", NULL           },
  { "IdMappingToken",    sizeof (CM_OBJECT_TOKEN), "0x%p", NULL           },
  { "Flags",             4,                        "0x%x", NULL           },
  { "CacheCoherent",     4,                        "0x%x", NULL           },
  { "AllocationHints",   1,                        "0x%x", NULL           },
  { "MemoryAccessFlags", 1,                        "0x%x", NULL           },
  { "AddressSizeLimit",  1,                        "0x%x", NULL           },
  { "ObjectName",        sizeof (CHAR8 *),         NULL,   PrintStringPtr },
  { "Identifier",        4,                        "0x%x", NULL           },
};

/** A parser for EArmObjRootComplex.
*/
STATIC CONST CM_OBJ_PARSER  CmArmRootComplexNodeParser[] = {
  { "Token",             sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "IdMappingCount",    4,                        "0x%x", NULL },
  { "IdMappingToken",    sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "CacheCoherent",     4,                        "0x%x", NULL },
  { "AllocationHints",   1,                        "0x%x", NULL },
  { "MemoryAccessFlags", 1,                        "0x%x", NULL },
  { "AtsAttribute",      4,                        "0x%x", NULL },
  { "PciSegmentNumber",  4,                        "0x%x", NULL },
  { "MemoryAddressSize", 1,                        "0x%x", NULL },
  { "PasidCapabilities", 2,                        "0x%x", NULL },
  { "Flags",             4,                        "0x%x", NULL },
  { "Identifier",        4,                        "0x%x", NULL },
};

/** A parser for EArmObjSmmuV1SmmuV2.
*/
STATIC CONST CM_OBJ_PARSER  CmArmSmmuV1SmmuV2NodeParser[] = {
  { "Token",                 sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "IdMappingCount",        4,                        "0x%x",   NULL },
  { "IdMappingToken",        sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "BaseAddress",           8,                        "0x%llx", NULL },
  { "Span",                  8,                        "0x%llx", NULL },
  { "Model",                 4,                        "0x%x",   NULL },
  { "Flags",                 4,                        "0x%x",   NULL },
  { "ContextInterruptCount", 4,                        "0x%x",   NULL },
  { "ContextInterruptToken", sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "PmuInterruptCount",     4,                        "0x%x",   NULL },
  { "PmuInterruptToken",     sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "SMMU_NSgIrpt",          4,                        "0x%x",   NULL },
  { "SMMU_NSgIrptFlags",     4,                        "0x%x",   NULL },
  { "SMMU_NSgCfgIrpt",       4,                        "0x%x",   NULL },
  { "SMMU_NSgCfgIrptFlags",  4,                        "0x%x",   NULL },
  { "Identifier",            4,                        "0x%x",   NULL },
};

/** A parser for EArmObjSmmuV3.
*/
STATIC CONST CM_OBJ_PARSER  CmArmSmmuV3NodeParser[] = {
  { "Token",                sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "IdMappingCount",       4,                        "0x%x",   NULL },
  { "IdMappingToken",       sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "BaseAddress",          8,                        "0x%llx", NULL },
  { "Flags",                4,                        "0x%x",   NULL },
  { "VatosAddress",         8,                        "0x%llx", NULL },
  { "Model",                4,                        "0x%x",   NULL },
  { "EventInterrupt",       4,                        "0x%x",   NULL },
  { "PriInterrupt",         4,                        "0x%x",   NULL },
  { "GerrInterrupt",        4,                        "0x%x",   NULL },
  { "SyncInterrupt",        4,                        "0x%x",   NULL },
  { "ProximityDomain",      4,                        "0x%x",   NULL },
  { "DeviceIdMappingIndex", 4,                        "0x%x",   NULL },
  { "Identifier",           4,                        "0x%x",   NULL },
  { "ProximityDomainToken", sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
};

/** A parser for EArmObjPmcg.
*/
STATIC CONST CM_OBJ_PARSER  CmArmPmcgNodeParser[] = {
  { "Token",             sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "IdMappingCount",    4,                        "0x%x",   NULL },
  { "IdMappingToken",    sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "BaseAddress",       8,                        "0x%llx", NULL },
  { "OverflowInterrupt", 4,                        "0x%x",   NULL },
  { "Page1BaseAddress",  8,                        "0x%llx", NULL },
  { "ReferenceToken",    sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "Identifier",        4,                        "0x%x",   NULL },
};

/** A parser for EArmObjGicItsIdentifierArray.
*/
STATIC CONST CM_OBJ_PARSER  CmArmGicItsIdentifierParser[] = {
  { "ItsId", 4, "0x%x", NULL }
};

/** A parser for EArmObjIdMappingArray.
*/
STATIC CONST CM_OBJ_PARSER  CmArmIdMappingParser[] = {
  { "InputBase",            4,                        "0x%x", NULL },
  { "NumIds",               4,                        "0x%x", NULL },
  { "OutputBase",           4,                        "0x%x", NULL },
  { "OutputReferenceToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "Flags",                4,                        "0x%x", NULL }
};

/** A parser for EArmObjSmmuInterruptArray.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonGenericInterruptParser[] = {
  { "Interrupt", 4, "0x%x", NULL },
  { "Flags",     4, "0x%x", NULL }
};

/** A parser for EArmObjPl050Info.
*/
STATIC CONST CM_OBJ_PARSER  CmArmPl050InfoParser[] = {
  { "IsMouse",     sizeof (BOOLEAN),                   "0x%x",   NULL },
  { "BaseAddress", sizeof (UINT64),                    "0x%llx", NULL },
  { "Interrupt",   sizeof (CM_ARM_EXTENDED_INTERRUPT),
    NULL, NULL, CmArchCommonGenericInterruptParser,
    ARRAY_SIZE (CmArchCommonGenericInterruptParser) },
};

/** A parser for EArchCommonObjProcHierarchyInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonProcHierarchyInfoParser[] = {
  { "Token",                      sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL        },
  { "Flags",                      4,                        "0x%x",   NULL        },
  { "ParentToken",                sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL        },
  { "AcpiIdObjectToken",          sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL        },
  { "NoOfPrivateResources",       4,                        "0x%x",   NULL        },
  { "PrivateResourcesArrayToken", sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL        },
  { "LpiToken",                   sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL        },
  { "OverrideNameUidEnabled",     1,                        "%d",     NULL        },
  { "OverrideName",               2,                        "0x%x",   NULL        },
  { "OverrideUid",                4,                        "0x%x",   NULL        },
  { "ProcessorId",                8,                        "0x%llx", NULL        },
  { "SocketDesignation",          SMBIOS_MAX_STRING_SIZE,   "%a",     PrintString },
  { "ProcessorManufacturer",      SMBIOS_MAX_STRING_SIZE,   "%a",     PrintString },
  { "ProcessorVersion",           SMBIOS_MAX_STRING_SIZE,   "%a",     PrintString },
  { "SerialNumber",               SMBIOS_MAX_STRING_SIZE,   "%a",     PrintString },
  { "AssetTag",                   SMBIOS_MAX_STRING_SIZE,   "%a",     PrintString },
  { "PartNumber",                 SMBIOS_MAX_STRING_SIZE,   "%a",     PrintString },
  { "SocketType",                 SMBIOS_MAX_STRING_SIZE,   "%a",     PrintString },
  { "StaToken",                   sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL        },
  { "MaxSpeed",                   2,                        "%d",     NULL        },
  { "CurrentSpeed",               2,                        "%d",     NULL        },
  { "ExternalClock",              2,                        "%d",     NULL        },
  { "ProcessorUpgrade",           1,                        "0x%x",   NULL        },
  { "Voltage",                    1,                        "0x%x",   NULL        },
};

/** A parser for EArchCommonObjCacheInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonCacheInfoParser[] = {
  { "Token",                 sizeof (CM_OBJECT_TOKEN), "0x%p", NULL        },
  { "NextLevelOfCacheToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL        },
  { "Size",                  4,                        "0x%x", NULL        },
  { "NumberOfSets",          4,                        "0x%x", NULL        },
  { "Associativity",         4,                        "0x%x", NULL        },
  { "Attributes",            1,                        "0x%x", NULL        },
  { "LineSize",              2,                        "0x%x", NULL        },
  { "CacheId",               4,                        "0x%x", NULL        },
  { "Level",                 4,                        "0x%x", NULL        },
  { "SocketDesignation",     SMBIOS_MAX_STRING_SIZE,   "%a",   PrintString },
};

/** A parser for EArchCommonObjCmRef.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonObjRefParser[] = {
  { "ReferenceToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL }
};

/** A parser for EArchCommonObjMemoryAffinityInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonMemoryAffinityInfoParser[] = {
  { "ProximityDomain",      4,                        "0x%x",   NULL },
  { "BaseAddress",          8,                        "0x%llx", NULL },
  { "Length",               8,                        "0x%llx", NULL },
  { "Flags",                4,                        "0x%x",   NULL },
  { "ProximityDomainToken", sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
};

/** A parser for EArchCommonObjDeviceHandleAcpi.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonDeviceHandleAcpiParser[] = {
  { "Hid", 8, "0x%llx", NULL },
  { "Uid", 4, "0x%x",   NULL }
};

/** A parser for EArchCommonObjDeviceHandlePci.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonDeviceHandlePciParser[] = {
  { "SegmentNumber",  2, "0x%x", NULL },
  { "BusNumber",      1, "0x%x", NULL },
  { "DeviceNumber",   1, "0x%x", NULL },
  { "FunctionNumber", 1, "0x%x", NULL }
};

/** A parser for EArchCommonObjGenericInitiatorAffinityInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonGenericInitiatorAffinityInfoParser[] = {
  { "ProximityDomain",      4,                        "0x%x", NULL },
  { "Flags",                4,                        "0x%x", NULL },
  { "DeviceHandleType",     1,                        "0x%x", NULL },
  { "DeviceHandleToken",    sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "ProximityDomainToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
};

/** A parser for EArmObjDmcPmuSocketInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmDmcPmuSocketInfoParser[] = {
  { "NumDevices",         1,                        "0x%x", NULL },
  { "DmcPmuRegInfoToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
};

/** A parser for EArmObjDmcPmuRegInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmDmcPmuRegInfoParser[] = {
  { "BaseAddress", 8,                                         "0x%llx", NULL },
  { "Length",      8,                                         "0x%llx", NULL },
  { "PmuIntr",     sizeof (CM_ARCH_COMMON_GENERIC_INTERRUPT),
    NULL, NULL, CmArchCommonGenericInterruptParser,
    ARRAY_SIZE (CmArchCommonGenericInterruptParser) },
};

/** A parser for EArmObjProcessorSpecificBlockInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmProcessorSpecificBlockInfoParser[] = {
  { "Revision",     sizeof (UINT16),                               "0x%x", NULL },
  { "VendorId",     sizeof (UINT16),                               "0x%x", NULL },
  { "SubType",      sizeof (ARM_PROCESSOR_SPECIFIC_DATA_SUB_TYPE), "0x%x", NULL },
  { "SubDataToken", sizeof (CM_OBJECT_TOKEN),                      "0x%p", NULL },
};

/** A parser for EArmObjProcessorSpecificSubDataArchInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmProcessorSpecificSubDataArchInfoParser[] = {
  { "Version",     sizeof (UINT16), "0x%x",   NULL },
  { "IdAA64Afr0",  sizeof (UINT64), "0x%llx", NULL },
  { "IdAA64Afr1",  sizeof (UINT64), "0x%llx", NULL },
  { "IdAA64Dfr0",  sizeof (UINT64), "0x%llx", NULL },
  { "IdAA64Dfr1",  sizeof (UINT64), "0x%llx", NULL },
  { "IdAA64Dfr2",  sizeof (UINT64), "0x%llx", NULL },
  { "IdAA64Fpfr0", sizeof (UINT64), "0x%llx", NULL },
  { "IdAA64Isar0", sizeof (UINT64), "0x%llx", NULL },
  { "IdAA64Isar1", sizeof (UINT64), "0x%llx", NULL },
  { "IdAA64Isar2", sizeof (UINT64), "0x%llx", NULL },
  { "IdAA64Isar3", sizeof (UINT64), "0x%llx", NULL },
  { "IdAA64Mmfr0", sizeof (UINT64), "0x%llx", NULL },
  { "IdAA64Mmfr1", sizeof (UINT64), "0x%llx", NULL },
  { "IdAA64Mmfr2", sizeof (UINT64), "0x%llx", NULL },
  { "IdAA64Mmfr3", sizeof (UINT64), "0x%llx", NULL },
  { "IdAA64Mmfr4", sizeof (UINT64), "0x%llx", NULL },
  { "IdAA64Pfr0",  sizeof (UINT64), "0x%llx", NULL },
  { "IdAA64Pfr1",  sizeof (UINT64), "0x%llx", NULL },
  { "IdAA64Pfr2",  sizeof (UINT64), "0x%llx", NULL },
  { "IdAA64Smfr0", sizeof (UINT64), "0x%llx", NULL },
  { "IdAA64Zfr0",  sizeof (UINT64), "0x%llx", NULL },
};

/** A parser for EArmObjCoresightPmuInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmCoresightPmuInfoParser[] = {
  { "Flags",                  sizeof (UINT8),           "0x%x",   NULL        },
  { "Type",                   sizeof (UINT16),          "0x%x",   NULL        },
  { "Identifier",             sizeof (UINT32),          "0x%x",   NULL        },
  { "BaseAddress0",           sizeof (UINT64),          "0x%llx", NULL        },
  { "BaseAddress1",           sizeof (UINT64),          "0x%llx", NULL        },
  { "OverflowInterrupt",      sizeof (UINT32),          "0x%x",   NULL        },
  { "OverflowInterruptFlags", sizeof (UINT32),          "0x%x",   NULL        },
  { "ProcNodeToken",          sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL        },
  { "TypeInstanceToken",      sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL        },
  { "AcpiDeviceHid",          sizeof (CHAR8) * 9,       "0x%a",   PrintString },
  { "AcpiDeviceUid",          sizeof (UINT32),          "0x%x",   NULL        },
  { "ImplementationId",       sizeof (UINT32),          "0x%x",   NULL        },
};

/** A parser for EArmObjBmuRegInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmBmuRegInfoParser[] = {
  { "BaseAddress", 8,                                         "0x%llx", NULL },
  { "Length",      8,                                         "0x%llx", NULL },
  { "BmuIntr",     sizeof (CM_ARCH_COMMON_GENERIC_INTERRUPT),
    NULL, NULL, CmArchCommonGenericInterruptParser,
    ARRAY_SIZE (CmArchCommonGenericInterruptParser) },
};

/** A parser for SCMI transport token arrays.
*/
STATIC CONST CM_OBJ_PARSER  CmArmScmiTransportTokenParser[] = {
  { "A2pTransportToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "P2aTransportToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
};

/** A parser for EArmObjScmiDeviceInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmScmiDeviceInfoParser[] = {
  { "Token",                sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "CommonTransportToken",
    sizeof (CM_OBJECT_TOKEN) * ArmScmiTransportDirectionMax,
    NULL,
    NULL,
    CmArmScmiTransportTokenParser,
    ARRAY_SIZE (CmArmScmiTransportTokenParser) },
  { "ProtocolInfoToken",    sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
};

/** A parser for EArmObjScmiPccTransportInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmScmiPccTransportInfoParser[] = {
  { "Token",            sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "PccSubspaceToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
};

/** A parser for EArmObjScmiProtocolInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmScmiProtocolInfoParser[] = {
  { "ProtocolType",            sizeof (CM_ARM_SCMI_PROTOCOL_TYPE), "0x%x", NULL },
  { "ExclusiveTransportToken",
    sizeof (CM_OBJECT_TOKEN) * ArmScmiTransportDirectionMax,
    NULL,
    NULL,
    CmArmScmiTransportTokenParser,
    ARRAY_SIZE (CmArmScmiTransportTokenParser) },
  { "NotificationsSupported",  sizeof (BOOLEAN),                   "0x%x", NULL },
};

/** A parser for EArmObjCmnInfo containing CMN information.
*/
STATIC CONST CM_OBJ_PARSER  CmArmCmnInfoParser[] = {
  { "PeriphBaseAddress",         8,                                         "0x%llx", NULL },
  { "PeriphBaseAddressLength",   8,                                         "0x%llx", NULL },
  { "RootNodeBaseAddress",       8,                                         "0x%llx", NULL },
  { "DtcCount",                  1,                                         "0x%x",   NULL },
  { "DtcIntr[0]",                sizeof (CM_ARCH_COMMON_GENERIC_INTERRUPT),
    NULL, NULL, CmArchCommonGenericInterruptParser,
    ARRAY_SIZE (CmArchCommonGenericInterruptParser) },
  { "DtcIntr[1]",                sizeof (CM_ARCH_COMMON_GENERIC_INTERRUPT),
    NULL, NULL, CmArchCommonGenericInterruptParser,
    ARRAY_SIZE (CmArchCommonGenericInterruptParser) },
  { "DtcIntr[2]",                sizeof (CM_ARCH_COMMON_GENERIC_INTERRUPT),
    NULL, NULL, CmArchCommonGenericInterruptParser,
    ARRAY_SIZE (CmArchCommonGenericInterruptParser) },
  { "DtcIntr[3]",                sizeof (CM_ARCH_COMMON_GENERIC_INTERRUPT),
    NULL, NULL, CmArchCommonGenericInterruptParser,
    ARRAY_SIZE (CmArchCommonGenericInterruptParser) },
  { "CmnType",                   sizeof (ARM_CMN_TYPE),                     "0x%x",   NULL },
  { "RootNodeBaseAddressLength", 8,                                         "0x%llx", NULL },
};

/** A parser for EArmObjGicIrsInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmGicIrsInfoParser[] = {
  { "Token",                sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "GicVersion",           sizeof (UINT32),          "0x%x",   NULL },
  { "GicIrsId",             sizeof (UINT32),          "0x%x",   NULL },
  { "Flags",                sizeof (UINT32),          "0x%x",   NULL },
  { "ConfigFrameBase",      sizeof (UINT64),          "0x%llx", NULL },
  { "SetLpiFrameBase",      sizeof (UINT64),          "0x%llx", NULL },
  { "ProximityDomain",      sizeof (UINT32),          "0x%x",   NULL },
  { "ProximityDomainToken", sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
};

/** A parser for EArmObjGicItsV5Info.
*/
STATIC CONST CM_OBJ_PARSER  CmArmGicItsV5InfoParser[] = {
  { "Token",                sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "GicItsId",             sizeof (UINT32),          "0x%x",   NULL },
  { "Flags",                sizeof (UINT32),          "0x%x",   NULL },
  { "PhysicalBaseAddress",  sizeof (UINT64),          "0x%llx", NULL },
  { "ProximityDomain",      sizeof (UINT32),          "0x%x",   NULL },
  { "ProximityDomainToken", sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
};

/** A parser for EArmObjGicItsV5TranslateFrameInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmGicItsV5TranslateFrameInfoParser[] = {
  { "ItsV5Token",            sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "ItsTranslateId",        sizeof (UINT32),          "0x%x",   NULL },
  { "ItsTranslateFrameBase", sizeof (UINT64),          "0x%llx", NULL },
};

/** A parser for EArmObjGicIwbInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmGicIwbInfoParser[] = {
  { "Token",           sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "GicIwbId",        sizeof (UINT32),          "0x%x",   NULL },
  { "ItsV5Token",      sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "ConfigFrameBase", sizeof (UINT64),          "0x%llx", NULL },
  { "DeviceId",        sizeof (UINT32),          "0x%x",   NULL },
  { "BaseGsiv",        sizeof (UINT32),          "0x%x",   NULL },
  { "NumWires",        sizeof (UINT32),          "0x%x",   NULL },
  { "IdMappingToken",  sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "Identifier",      sizeof (UINT32),          "0x%x",   NULL },
};

/** A parser for EArmObjAestBitmapArray.
*/
STATIC CONST CM_OBJ_PARSER  CmArmAestBitmapWordParser[] = {
  { "Word", sizeof (UINT64), "0x%llx", NULL }
};

/** A parser for EArmObjAestInterruptArray.
*/
STATIC CONST CM_OBJ_PARSER  CmArmAestInterruptParser[] = {
  { "Type",             sizeof (UINT8),                            "0x%x", NULL },
  { "Interrupt",        sizeof (CM_ARCH_COMMON_GENERIC_INTERRUPT), NULL,   NULL,
    CmArchCommonGenericInterruptParser, ARRAY_SIZE (CmArchCommonGenericInterruptParser) },
  { "FhiOnUeSupported", sizeof (BOOLEAN),                          "0x%x", NULL }
};

/** A parser for the interface embedded in AEST node objects.
*/
STATIC CONST CM_OBJ_PARSER  CmArmAestInterfaceParser[] = {
  { "Type",                                       sizeof (UINT8),           "0x%x",   NULL },
  { "GroupFormat",                                sizeof (UINT8),           "0x%x",   NULL },
  { "Flags",                                      sizeof (UINT32),          "0x%x",   NULL },
  { "BaseAddress",                                sizeof (UINT64),          "0x%llx", NULL },
  { "StartErrorRecordIndex",                      sizeof (UINT32),          "0x%x",   NULL },
  { "NumberErrorRecords",                         sizeof (UINT32),          "0x%x",   NULL },
  { "ImplementedBitmapToken",                     sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "GroupStatusBitmapToken",                     sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "AddressModeBitmapToken",                     sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "ProcessorHierarchyToken",                    sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "ArmErrorNodeDeviceUid",                      sizeof (UINT32),          "0x%x",   NULL },
  { "GroupStatusRegistersBaseAddress",            sizeof (UINT64),          "0x%llx", NULL },
  { "FaultInjectionRegistersBaseAddress",         sizeof (UINT64),          "0x%llx", NULL },
  { "InterruptConfigurationRegistersBaseAddress", sizeof (UINT64),          "0x%llx", NULL }
};

/** A parser for the fields shared by AEST node objects.
*/
STATIC CONST CM_OBJ_PARSER  CmArmAestCommonParser[] = {
  { "TimestampRate",               sizeof (UINT64),                "0x%llx", NULL },
  { "TimebaseOffset",              sizeof (INT64),                 "%lld",   NULL },
  { "ErrorInjectionCountdownRate", sizeof (UINT64),                "0x%llx", NULL },
  { "Interface",                   sizeof (CM_ARM_AEST_INTERFACE), NULL,     NULL,
    CmArmAestInterfaceParser, ARRAY_SIZE (CmArmAestInterfaceParser) },
  { "InterruptArrayToken",         sizeof (CM_OBJECT_TOKEN),       "0x%p",   NULL }
};

/** A parser for EArmObjAestProcessorNode.
*/
STATIC CONST CM_OBJ_PARSER  CmArmAestProcessorNodeParser[] = {
  { "Common",       sizeof (CM_ARM_AEST_COMMON),             NULL,   NULL,
    CmArmAestCommonParser, ARRAY_SIZE (CmArmAestCommonParser) },
  { "ResourceType", sizeof (UINT8),                          "0x%x", NULL },
  { "Flags",        sizeof (UINT8),                          "0x%x", NULL },
  { "Resource",     sizeof (CM_ARM_AEST_PROCESSOR_RESOURCE), NULL,   HexDump }
};

/** A parser for EArmObjAestMemoryNode.
*/
STATIC CONST CM_OBJ_PARSER  CmArmAestMemoryNodeParser[] = {
  { "Common",               sizeof (CM_ARM_AEST_COMMON), NULL,   NULL,
    CmArmAestCommonParser, ARRAY_SIZE (CmArmAestCommonParser) },
  { "ProximityDomainToken", sizeof (CM_OBJECT_TOKEN),    "0x%p", NULL }
};

/** A parser for EArmObjAestSmmuNode.
*/
STATIC CONST CM_OBJ_PARSER  CmArmAestSmmuNodeParser[] = {
  { "Common",            sizeof (CM_ARM_AEST_COMMON), NULL,   NULL,
    CmArmAestCommonParser, ARRAY_SIZE (CmArmAestCommonParser) },
  { "SmmuToken",         sizeof (CM_OBJECT_TOKEN),    "0x%p", NULL },
  { "SubcomponentToken", sizeof (CM_OBJECT_TOKEN),    "0x%p", NULL }
};

/** A parser for EArmObjAestVendorNode.
*/
STATIC CONST CM_OBJ_PARSER  CmArmAestVendorNodeParser[] = {
  { "Common",     sizeof (CM_ARM_AEST_COMMON),                         NULL,   NULL,
    CmArmAestCommonParser, ARRAY_SIZE (CmArmAestCommonParser) },
  { "HardwareId", sizeof (((CM_ARM_AEST_VENDOR_NODE *)0)->HardwareId), NULL,   HexDump },
  { "UniqueId",   sizeof (UINT32),                                     "0x%x", NULL },
  { "VendorData", sizeof (((CM_ARM_AEST_VENDOR_NODE *)0)->VendorData), NULL,   HexDump }
};

/** A parser for EArmObjAestGicNode.
*/
STATIC CONST CM_OBJ_PARSER  CmArmAestGicNodeParser[] = {
  { "Common",        sizeof (CM_ARM_AEST_COMMON), NULL,   NULL,
    CmArmAestCommonParser, ARRAY_SIZE (CmArmAestCommonParser) },
  { "InterfaceType", sizeof (UINT32),             "0x%x", NULL },
  { "InstanceToken", sizeof (CM_OBJECT_TOKEN),    "0x%p", NULL }
};

/** A parser for EArmObjAestPcieRootComplexNode.
*/
STATIC CONST CM_OBJ_PARSER  CmArmAestPcieRootComplexNodeParser[] = {
  { "Common",           sizeof (CM_ARM_AEST_COMMON), NULL,   NULL,
    CmArmAestCommonParser, ARRAY_SIZE (CmArmAestCommonParser) },
  { "RootComplexToken", sizeof (CM_OBJECT_TOKEN),    "0x%p", NULL }
};

/** A parser for EArmObjAestProxyNode.
*/
STATIC CONST CM_OBJ_PARSER  CmArmAestProxyNodeParser[] = {
  { "Common",      sizeof (CM_ARM_AEST_COMMON), NULL,     NULL,
    CmArmAestCommonParser, ARRAY_SIZE (CmArmAestCommonParser) },
  { "NodeAddress", sizeof (UINT64),             "0x%llx", NULL }
};

/** A parser for the EFI_ACPI_6_3_GENERIC_ADDRESS_STRUCTURE structure.
*/
STATIC CONST CM_OBJ_PARSER  AcpiGenericAddressParser[] = {
  { "AddressSpaceId",    1, "%d",     NULL },
  { "RegisterBitWidth",  1, "%d",     NULL },
  { "RegisterBitOffset", 1, "%d",     NULL },
  { "AccessSize",        1, "%d",     NULL },
  { "Address",           8, "0x%llx", NULL },
};

/** A parser for the EFI_ACPI_6_6_HARDWARE_ERROR_NOTIFICATION_STRUCTURE structure.
*/
STATIC CONST CM_OBJ_PARSER  AcpiHwErrNotificationParser[] = {
  { "Type",                           1, "0x%x", NULL },
  { "Length",                         1, "0x%x", NULL },
  { "ConfigurationWriteEnable",       2, "0x%x", NULL },
  { "PollInterval",                   4, "0x%x", NULL },
  { "Vector",                         4, "0x%x", NULL },
  { "SwitchToPollingThresholdValue",  4, "0x%x", NULL },
  { "SwitchToPollingThresholdWindow", 4, "0x%x", NULL },
  { "ErrorThresholdValue",            4, "0x%x", NULL },
  { "ErrorThresholdWindow",           4, "0x%x", NULL },
};

/** A parser for EArchCommonObjLpiInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonLpiInfoParser[] = {
  { "MinResidency",             4,                                               "0x%x",   NULL        },
  { "WorstCaseWakeLatency",     4,                                               "0x%x",   NULL        },
  { "Flags",                    4,                                               "0x%x",   NULL        },
  { "ArchFlags",                4,                                               "0x%x",   NULL        },
  { "ResCntFreq",               4,                                               "0x%x",   NULL        },
  { "EnableParentState",        4,                                               "0x%x",   NULL        },
  { "IsInteger",                1,                                               "%d",     NULL        },
  { "IntegerEntryMethod",       8,                                               "0x%llx", NULL        },
  { "RegisterEntryMethod",      sizeof (EFI_ACPI_6_3_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "ResidencyCounterRegister", sizeof (EFI_ACPI_6_3_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "UsageCounterRegister",     sizeof (EFI_ACPI_6_3_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "StateName",                16,                                              NULL,     PrintString },
};

/** A parser for EArchCommonObjPciAddressMapInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonPciAddressMapInfoParser[] = {
  { "SpaceCode",   1, "%d",     NULL },
  { "PciAddress",  8, "0x%llx", NULL },
  { "CpuAddress",  8, "0x%llx", NULL },
  { "AddressSize", 8, "0x%llx", NULL },
};

/** A parser for EArchCommonObjPciInterruptMapInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonPciInterruptMapInfoParser[] = {
  { "PciBus",        1,                                         "0x%x", NULL },
  { "PciDevice",     1,                                         "0x%x", NULL },
  { "PciInterrupt",  1,                                         "0x%x", NULL },
  { "IntcInterrupt", sizeof (CM_ARCH_COMMON_GENERIC_INTERRUPT),
    NULL, NULL, CmArchCommonGenericInterruptParser,
    ARRAY_SIZE (CmArchCommonGenericInterruptParser) },
};

/** A parser for EArmObjRmr.
*/
STATIC CONST CM_OBJ_PARSER  CmArmRmrInfoParser[] = {
  { "Token",             sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "IdMappingCount",    4,                        "0x%x", NULL },
  { "IdMappingToken",    sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "Identifier",        4,                        "0x%x", NULL },
  { "Flags",             4,                        "0x%x", NULL },
  { "MemRangeDescCount", 4,                        "0x%x", NULL },
  { "MemRangeDescToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
};

/** A parser for EArmObjMemoryRangeDescriptor.
*/
STATIC CONST CM_OBJ_PARSER  CmArmMemoryRangeDescriptorInfoParser[] = {
  { "BaseAddress", 8, "0x%llx", NULL },
  { "Length",      8, "0x%llx", NULL },
};

/** A parser for EArchCommonObjCpcInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonCpcInfoParser[] = {
  { "Revision",                              4,                                               "0x%lx", NULL },
  { "HighestPerformanceBuffer",              sizeof (EFI_ACPI_6_4_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "HighestPerformanceInteger",             4,                                               "0x%lx", NULL },
  { "NominalPerformanceBuffer",              sizeof (EFI_ACPI_6_4_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "NominalPerformanceInteger",             4,                                               "0x%lx", NULL },
  { "LowestNonlinearPerformanceBuffer",      sizeof (EFI_ACPI_6_4_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "LowestNonlinearPerformanceInteger",     4,                                               "0x%lx", NULL },
  { "LowestPerformanceBuffer",               sizeof (EFI_ACPI_6_4_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "LowestPerformanceInteger",              4,                                               "0x%lx", NULL },
  { "GuaranteedPerformanceRegister",         sizeof (EFI_ACPI_6_4_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "DesiredPerformanceRegister",            sizeof (EFI_ACPI_6_4_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "MinimumPerformanceRegister",            sizeof (EFI_ACPI_6_4_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "MaximumPerformanceRegister",            sizeof (EFI_ACPI_6_4_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "PerformanceReductionToleranceRegister", sizeof (EFI_ACPI_6_4_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "TimeWindowRegister",                    sizeof (EFI_ACPI_6_4_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "CounterWraparoundTimeBuffer",           sizeof (EFI_ACPI_6_4_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "CounterWraparoundTimeInteger",          4,                                               "0x%lx", NULL },
  { "ReferencePerformanceCounterRegister",   sizeof (EFI_ACPI_6_4_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "DeliveredPerformanceCounterRegister",   sizeof (EFI_ACPI_6_4_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "PerformanceLimitedRegister",            sizeof (EFI_ACPI_6_4_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "CPPCEnableRegister",                    sizeof (EFI_ACPI_6_4_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "AutonomousSelectionEnableBuffer",       sizeof (EFI_ACPI_6_4_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "AutonomousSelectionEnableInteger",      4,                                               "0x%lx", NULL },
  { "AutonomousActivityWindowRegister",      sizeof (EFI_ACPI_6_4_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "EnergyPerformancePreferenceRegister",   sizeof (EFI_ACPI_6_4_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "ReferencePerformanceBuffer",            sizeof (EFI_ACPI_6_4_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "ReferencePerformanceInteger",           4,                                               "0x%lx", NULL },
  { "LowestFrequencyBuffer",                 sizeof (EFI_ACPI_6_4_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "LowestFrequencyInteger",                4,                                               "0x%lx", NULL },
  { "NominalFrequencyBuffer",                sizeof (EFI_ACPI_6_4_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "NominalFrequencyInteger",               4,                                               "0x%lx", NULL },
};

/** A parser for the PCC_MAILBOX_REGISTER_INFO struct.
*/
STATIC CONST CM_OBJ_PARSER  CmArmMailboxRegisterInfoParser[] = {
  { "Register",     sizeof (EFI_ACPI_6_4_GENERIC_ADDRESS_STRUCTURE), NULL,     NULL,
    AcpiGenericAddressParser, ARRAY_SIZE (AcpiGenericAddressParser) },
  { "PreserveMask", 8,                                               "0x%llx", NULL },
  { "WriteMask",    8,                                               "0x%llx", NULL },
};

/** A parser for the PCC_SUBSPACE_CHANNEL_TIMING_INFO struct.
*/
STATIC CONST CM_OBJ_PARSER  CmArmPccSubspaceChannelTimingInfoParser[] = {
  { "NominalLatency",           4, "0x%x", NULL },
  { "MaxPeriodicAccessRate",    4, "0x%x", NULL },
  { "MinRequestTurnaroundTime", 2, "0x%x", NULL },
};

/** A parser for EArchCommonObjPccSubspaceType0Info.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonPccSubspaceType0InfoParser[] = {
  { "SubspaceId",    1,                                         "0x%x",   NULL },
  { "Type",          1,                                         "0x%x",   NULL },
  { "BaseAddress",   8,                                         "0x%llx", NULL },
  { "AddressLength", 8,                                         "0x%llx", NULL },
  { "DoorbellReg",   sizeof (PCC_MAILBOX_REGISTER_INFO),
    NULL, NULL, CmArmMailboxRegisterInfoParser,
    ARRAY_SIZE (CmArmMailboxRegisterInfoParser) },
  { "ChannelTiming", sizeof (PCC_SUBSPACE_CHANNEL_TIMING_INFO),
    NULL, NULL, CmArmPccSubspaceChannelTimingInfoParser,
    ARRAY_SIZE (CmArmPccSubspaceChannelTimingInfoParser) },
};

/** A parser for EArchCommonObjPccSubspaceType1Info.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonPccSubspaceType1InfoParser[] = {
  { "GenericPccInfo", sizeof (PCC_SUBSPACE_GENERIC_INFO),
    NULL, NULL, CmArchCommonPccSubspaceType0InfoParser,
    ARRAY_SIZE (CmArchCommonPccSubspaceType0InfoParser) },
  { "PlatIrq",        sizeof (CM_ARCH_COMMON_GENERIC_INTERRUPT),
    NULL, NULL, CmArchCommonGenericInterruptParser,
    ARRAY_SIZE (CmArchCommonGenericInterruptParser) },
};

/** A parser for EArchCommonObjPccSubspaceType2Info.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonPccSubspaceType2InfoParser[] = {
  { "GenericPccInfo", sizeof (PCC_SUBSPACE_GENERIC_INFO),
    NULL, NULL, CmArchCommonPccSubspaceType0InfoParser,
    ARRAY_SIZE (CmArchCommonPccSubspaceType0InfoParser) },
  { "PlatIrq",        sizeof (CM_ARCH_COMMON_GENERIC_INTERRUPT),NULL,NULL,
    CmArchCommonGenericInterruptParser, ARRAY_SIZE (CmArchCommonGenericInterruptParser) },
  { "PlatIrqAckReg",  sizeof (PCC_MAILBOX_REGISTER_INFO),
    NULL, NULL, CmArmMailboxRegisterInfoParser,
    ARRAY_SIZE (CmArmMailboxRegisterInfoParser) },
};

/** A parser for EArchCommonObjPccSubspaceType3Info or EArchCommonObjPccSubspaceType4Info.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonPccSubspaceType34InfoParser[] = {
  { "GenericPccInfo",       sizeof (PCC_SUBSPACE_GENERIC_INFO),
    NULL, NULL, CmArchCommonPccSubspaceType0InfoParser,
    ARRAY_SIZE (CmArchCommonPccSubspaceType0InfoParser) },
  { "PlatIrq",              sizeof (CM_ARCH_COMMON_GENERIC_INTERRUPT),NULL,NULL,
    CmArchCommonGenericInterruptParser, ARRAY_SIZE (CmArchCommonGenericInterruptParser) },
  { "PlatIrqAckReg",        sizeof (PCC_MAILBOX_REGISTER_INFO),
    NULL, NULL, CmArmMailboxRegisterInfoParser,
    ARRAY_SIZE (CmArmMailboxRegisterInfoParser) },
  { "CmdCompleteCheckReg",  sizeof (PCC_MAILBOX_REGISTER_INFO),
    NULL, NULL, CmArmMailboxRegisterInfoParser,
    ARRAY_SIZE (CmArmMailboxRegisterInfoParser) },
  { "CmdCompleteUpdateReg", sizeof (PCC_MAILBOX_REGISTER_INFO),
    NULL, NULL, CmArmMailboxRegisterInfoParser,
    ARRAY_SIZE (CmArmMailboxRegisterInfoParser) },
  { "ErrorStatusReg",       sizeof (PCC_MAILBOX_REGISTER_INFO),
    NULL, NULL, CmArmMailboxRegisterInfoParser,
    ARRAY_SIZE (CmArmMailboxRegisterInfoParser) },
};

/** A parser for EArchCommonObjPccSubspaceType5Info.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonPccSubspaceType5InfoParser[] = {
  { "GenericPccInfo",      sizeof (PCC_SUBSPACE_GENERIC_INFO),
    NULL, NULL, CmArchCommonPccSubspaceType0InfoParser,
    ARRAY_SIZE (CmArchCommonPccSubspaceType0InfoParser) },
  { "Version",             2,                                        "0x%x",NULL },
  { "PlatIrq",             sizeof (CM_ARCH_COMMON_GENERIC_INTERRUPT),NULL,  NULL,
    CmArchCommonGenericInterruptParser, ARRAY_SIZE (CmArchCommonGenericInterruptParser) },
  { "CmdCompleteCheckReg", sizeof (PCC_MAILBOX_REGISTER_INFO),
    NULL, NULL, CmArmMailboxRegisterInfoParser,
    ARRAY_SIZE (CmArmMailboxRegisterInfoParser) },
  { "ErrorStatusReg",      sizeof (PCC_MAILBOX_REGISTER_INFO),
    NULL, NULL, CmArmMailboxRegisterInfoParser,
    ARRAY_SIZE (CmArmMailboxRegisterInfoParser) },
};

/** A parser for EArmObjEtInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArmEtInfo[] = {
  { "EtType", sizeof (ARM_ET_TYPE), "0x%x", NULL }
};

/** A parser for EArchCommonObjPsdInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonPsdInfoParser[] = {
  { "Revision",  1, "0x%x", NULL },
  { "DomainId",  4, "0x%x", NULL },
  { "CoordType", 4, "0x%x", NULL },
  { "NumProc",   4, "0x%x", NULL },
};

/** A parser for EArchCommonObjTpm2InterfaceInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonTpm2InterfaceInfo[] = {
  { "PlatformClass",             sizeof (UINT16),                                               "0x%x",   NULL    },
  { "AddressOfControlArea",      sizeof (UINT64),                                               "0x%llx", NULL    },
  { "StartMethod",               sizeof (UINT32),                                               "0x%x",   NULL    },
  { "StartMethodParametersSize", sizeof (UINT8),                                                "0x%x",   NULL    },
  { "StartMethodParameters",     EFI_TPM2_ACPI_TABLE_START_METHOD_SPECIFIC_PARAMETERS_MAX_SIZE, NULL,     HexDump },
  { "Laml",                      sizeof (UINT32),                                               "0x%x",   NULL    },
  { "Lasa",                      sizeof (UINT64),                                               "0x%llx", NULL    },
};

/** A parser for EArchCommonObjSpmiInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonSpmiInterfaceInfoParser[] = {
  { "InterfaceType", sizeof (UINT8),                                  "0x%x", NULL },
  { "BaseAddress",   sizeof (EFI_ACPI_6_5_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser, ARRAY_SIZE (AcpiGenericAddressParser) },
};

/** A parser for EArchCommonObjSpmiInterruptDeviceInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonSpmiInterruptDeviceInfoParser[] = {
  { "InterruptType",         sizeof (UINT8),  "0x%x", NULL },
  { "GPE",                   sizeof (UINT8),  "0x%x", NULL },
  { "PciDeviceFlag",         sizeof (UINT8),  "0x%x", NULL },
  { "GlobalSystemInterrupt", sizeof (UINT32), "0x%x", NULL },
  { "DeviceId",              sizeof (UINT32), "0x%x", NULL }
};

STATIC CONST CM_OBJ_PARSER  CmArchCommonCstInfoParser[] = {
  { "Register",
    sizeof (EFI_ACPI_6_5_GENERIC_ADDRESS_STRUCTURE),
    NULL,
    NULL,
    AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "Type",    1,  "0x%x", NULL },
  { "Latency", 2,  "0x%x", NULL },
  { "Power",   4,  "0x%x", NULL }
};

/** A parser for EArchCommonObjCsdInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonCsdInfoParser[] = {
  { "Revision",       1,                        "0x%x", NULL },
  { "Domain",         4,                        "0x%x", NULL },
  { "CoordType",      4,                        "0x%x", NULL },
  { "NumProcessors",  4,                        "0x%x", NULL },
  { "CstPkgRefToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL }
};

/** A parser for EArchCommonObjPctInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonPctInfoParser[] = {
  { "ControlRegister",
    sizeof (EFI_ACPI_6_5_GENERIC_ADDRESS_STRUCTURE),
    NULL,
    NULL,
    AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "StatusRegister",
    sizeof (EFI_ACPI_6_5_GENERIC_ADDRESS_STRUCTURE),
    NULL,
    NULL,
    AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) }
};

/** A parser for EArchCommonObjPssInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonPssInfoParser[] = {
  { "CoreFrequency",    4, "0x%x", NULL },
  { "Power",            4, "0x%x", NULL },
  { "Latency",          4, "0x%x", NULL },
  { "BusMasterLatency", 4, "0x%x", NULL },
  { "Control",          4, "0x%x", NULL },
  { "Status",           4, "0x%x", NULL }
};

/** A parser for EArchCommonObjPpcInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonPpcInfoParser[] = {
  { "PstateCount", 4, "0x%x", NULL }
};

/** A parser for EArchCommonObjStaInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonStaInfoParser[] = {
  { "DeviceStatus", 4, "0x%x", NULL }
};

/** A parser for EArchCommonObjMemoryRangeDescriptor.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonObjMemoryRangeDescriptor[] = {
  { "BaseAddress", sizeof (UINT64), "0x%llx", NULL },
  { "Length",      sizeof (UINT64), "0x%llx", NULL },
};

/** A parser for EArchCommonObjGenericDbg2DeviceInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonObjDbg2DeviceInfo[] = {
  { "AddressResourceToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL        },
  { "PortType",             sizeof (UINT16),          "0x%x", NULL        },
  { "PortSubtype",          sizeof (UINT16),          "0x%x", NULL        },
  { "AccessSize",           sizeof (UINT8),           "0x%x", NULL        },
  { "ObjectName",           AML_NAME_SEG_SIZE + 1,    NULL,   PrintString }
};

/** A parser for EArchCommonObjCxlHostBridgeInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonObjCxlHostBridgeInfo[] = {
  { "Token",                 sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "Uid",                   sizeof (UINT32),          "0x%x",   NULL },
  { "Version",               sizeof (UINT32),          "0x%x",   NULL },
  { "ComponentRegisterBase", sizeof (UINT64),          "0x%llx", NULL },
};

STATIC CONST CM_OBJ_PARSER  CmArchCommonObjInterleaveTargetTokenParser[] = {
  { "InterleaveTargetToken[0]",  sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "InterleaveTargetToken[1]",  sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "InterleaveTargetToken[2]",  sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "InterleaveTargetToken[3]",  sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "InterleaveTargetToken[4]",  sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "InterleaveTargetToken[5]",  sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "InterleaveTargetToken[6]",  sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "InterleaveTargetToken[7]",  sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "InterleaveTargetToken[8]",  sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "InterleaveTargetToken[9]",  sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "InterleaveTargetToken[10]", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "InterleaveTargetToken[11]", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "InterleaveTargetToken[12]", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "InterleaveTargetToken[13]", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "InterleaveTargetToken[14]", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "InterleaveTargetToken[15]", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
};

/** A parser for EArchCommonObjCxlFixedMemoryWindowInfo
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonObjCxlFixedMemoryWindowInfo[] = {
  { "BaseHostPhysicalAddress",         sizeof (UINT64), "0x%llx", NULL },
  { "WindowSizeBytes",                 sizeof (UINT64), "0x%llx", NULL },
  { "NumberOfInterleaveWays",          sizeof (UINT8),  "%d",     NULL },
  { "InterleaveArithmetic",            sizeof (UINT8),  "%d",     NULL },
  { "HostBridgeInterleaveGranularity", sizeof (UINT32), "0x%x",   NULL },
  { "WindowRestrictions",              sizeof (UINT16), "0x%x",   NULL },
  { "QtgId",                           sizeof (UINT16), "%d",     NULL },
  { "InterleaveTargetTokens",
    sizeof (CM_OBJECT_TOKEN) * CFMWS_MAX_INTERLEAVE_WAYS,
    NULL,
    NULL,
    CmArchCommonObjInterleaveTargetTokenParser,
    ARRAY_SIZE (CmArchCommonObjInterleaveTargetTokenParser) },
};

/** A parser for EArchCommonObjProximityDomainInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonProximityDomainInfo[] = {
  { "GenerateDomainId", 1, "%d", NULL },
  { "DomainId",         4, "%d", NULL,},
};

/** A parser for EArchCommonObjProximityDomainRelationInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonProximityDomainRelationInfo[] = {
  { "FirstDomainToken",  sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "SecondDomainToken", sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "Relation",          8,                        "0x%lld", NULL },
};

/** A parser for EArchCommonObjSystemLocalityInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonSystemLocalityInfo[] = {
  { "RelativeDistanceArray", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
};

/** A parser for EArchCommonObjMemoryProximityDomainAttrInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonMemoryProximityDomainAttrInfo[] = {
  { "Flags",                    2,                        "0x%x", NULL },
  { "InitiatorProximityDomain", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "MemoryProximityDomain",    sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
};

/** A parser for EArchCommonObjMemoryLatBwInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonMemoryLatBwInfo[] = {
  { "Flags",                 1,                        "0x%x", NULL },
  { "DataType",              1,                        "%d",   NULL },
  { "MinTransferSize",       1,                        "%d",   NULL },
  { "EntryBaseUnit",         8,                        "%lld", NULL },
  { "RelativeDistanceArray", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
};

/** A parser for EArchCommonObjMemoryCacheInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonMemoryCacheInfo[] = {
  { "MemoryProximityDomain", sizeof (CM_OBJECT_TOKEN), "0x%p",  NULL },
  { "MemorySideCacheSize",   8,                        "0x%lx", NULL },
  { "CacheAttributes",       4,                        "0x%x",  NULL,},
};

/** A parser for EArchCommonObjSpcrInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonObjSpcrInfoParser[] = {
  { "InterruptType", 1, "0x%x", NULL },
  { "TerminalType",  1, "0x%x", NULL },
};

/** A parser for ERiscVObjRintcInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmRiscVRintcInfoParser[] = {
  { "Version",              1,                        "0x%x",   NULL },
  { "Flags",                4,                        "0x%x",   NULL },
  { "HartId",               8,                        "0x%llx", NULL },
  { "AcpiProcessorUid",     4,                        "0x%x",   NULL },
  { "ExtIntcId",            4,                        "0x%x",   NULL },
  { "ImsicBaseAddress",     8,                        "0x%llx", NULL },
  { "ImsicSize",            4,                        "0x%llx", NULL },
  { "ProximityDomain",      4,                        "0x%llx", NULL },
  { "ClockDomain",          4,                        "0x%llx", NULL },
  { "AffinityFlags",        4,                        "0x%llx", NULL },
  { "CmoToken",             sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "IsaStringToken",       sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "MmuToken",             sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "CpcToken",             sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "ProximityDomainToken", sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
  { "ClockDomainToken",     sizeof (CM_OBJECT_TOKEN), "0x%p",   NULL },
};

/** A parser for ERiscVObjImsicInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmRiscVImsicInfoParser[] = {
  { "Version",         1, "0x%x", NULL },
  { "Flags",           4, "0x%x", NULL },
  { "NumSmodeIds",     2, "0x%x", NULL },
  { "NumGmodeIds",     2, "0x%x", NULL },
  { "GuestIndexBits",  1, "0x%x", NULL },
  { "HartIndexBits",   1, "0x%x", NULL },
  { "GroupIndexBits",  1, "0x%x", NULL },
  { "GroupIndexShift", 1, "0x%x", NULL },
};

/** A parser for PLIC_APLIC_COMMON_INFO.
*/
STATIC CONST CM_OBJ_PARSER  CmPlicAplicCommonInfoParser[] = {
  { "Version",    1, "0x%x",  NULL       },
  { "Id",         1, "0x%x",  NULL       },
  { "NumIrqs",    2, "0x%x",  NULL       },
  { "Flags",      4, "0x%x",  NULL       },
  { "HardwareId", 8, NULL,    PrintChars },
  { "Address",    8, "0x%lx", NULL       },
  { "Size",       4, "0x%x",  NULL       },
  { "GsiBase",    4, "0x%x",  NULL       },
};

/** A parser for ERiscVObjAplicInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmRiscVAplicInfoParser[] = {
  { "Aplic",   sizeof (PLIC_APLIC_COMMON_INFO),
    NULL, NULL, CmPlicAplicCommonInfoParser,
    ARRAY_SIZE (CmPlicAplicCommonInfoParser) },
  { "NumIdcs", 2,                              "0x%x",NULL },
};

/** A parser for ERiscVObjPlicInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmRiscVPlicInfoParser[] = {
  { "Plic",        sizeof (PLIC_APLIC_COMMON_INFO),
    NULL, NULL, CmPlicAplicCommonInfoParser,
    ARRAY_SIZE (CmPlicAplicCommonInfoParser) },
  { "MaxPriority", 2,                              "0x%x",NULL },
};

/** A parser for ERiscVObjIsaStringInfo
*/
STATIC CONST CM_OBJ_PARSER  CmRiscVIsaStringInfoParser[] = {
  { "Token",      sizeof (CM_OBJECT_TOKEN), "0x%p", NULL        },
  { "ISA Length", 2,                        "0x%x", NULL        },
  { "Isa String", MAX_ISA_STRING_LENGTH,    NULL,   PrintString },
};

/** A parser for ERiscVObjCmoInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmRiscVCmoInfoParser[] = {
  { "Token",           sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "CBOM Block Size", 1,                        "0x%x", NULL },
  { "CBOP Block Size", 1,                        "0x%x", NULL },
  { "CBOZ Block Size", 1,                        "0x%x", NULL },
};

/** A parser for ERiscVObjMmuInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmRiscVMmuInfoParser[] = {
  { "Token",    sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "MMU Type", 1,                        "0x%x", NULL },
};

/** A parser for ERiscVObjTimerInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmRiscVTimerInfoParser[] = {
  { "Flags",                4, "0x%x",  NULL },
  { "Timer Base Frequency", 8, "0x%lx", NULL },
};

/** A parser for ERiscVObjProcessorSpecificBlockInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmRiscVProcessorSpecificBlockInfoParser[] = {
  { "Revision", sizeof (UINT16), "0x%x",  NULL },
  { "HartId",   sizeof (UINT64), "0x%lx", NULL },
  { "VendorId", sizeof (UINT64), "0x%lx", NULL },
  { "ArchId",   sizeof (UINT64), "0x%lx", NULL },
  { "ImplId",   sizeof (UINT64), "0x%lx", NULL },
};

/** A parser for ERiscVObjRimtIommuInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmRiscVRimtIommuInfoParser[] = {
  { "Token",              sizeof (CM_OBJECT_TOKEN), "0x%p",  NULL       },
  { "HardwareId",         RISCV_HWID_LENGTH,        NULL,    PrintChars },
  { "BaseAddress",        8,                        "0x%lx", NULL       },
  { "Flags",              4,                        "0x%x",  NULL       },
  { "ProximityDomain",    4,                        "0x%x",  NULL       },
  { "PcieSegmentNumber",  2,                        "0x%x",  NULL       },
  { "PcieBdf",            2,                        "0x%x",  NULL       },
  { "InterruptWireCount", 4,                        "0x%x",  NULL       },
  { "InterruptWireToken", sizeof (CM_OBJECT_TOKEN), "0x%p",  NULL       },
};

/** A parser for ERiscVObjRimtInterruptWireInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmRiscVRimtInterruptWireInfoParser[] = {
  { "InterruptNumber", 4, "0x%x", NULL },
  { "Flags",           4, "0x%x", NULL },
};

/** A parser for ERiscVObjRimtPcieRcInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmRiscVRimtPcieRcInfoParser[] = {
  { "Token",             sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "Flags",             4,                        "0x%x", NULL },
  { "PcieSegmentNumber", 2,                        "0x%x", NULL },
  { "IdMappingCount",    4,                        "0x%x", NULL },
  { "IdMappingToken",    sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
};

/** A parser for ERiscVObjRimtPlatformDeviceInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmRiscVRimtPlatformDeviceInfoParser[] = {
  { "Token",            sizeof (CM_OBJECT_TOKEN), "0x%p", NULL           },
  { "DeviceObjectName", sizeof (CHAR8 *),         NULL,   PrintStringPtr },
  { "IdMappingCount",   4,                        "0x%x", NULL           },
  { "IdMappingToken",   sizeof (CM_OBJECT_TOKEN), "0x%p", NULL           },
};

/** A parser for ERiscVObjRimtIdMappingInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmRiscVRimtIdMappingInfoParser[] = {
  { "SourceIdBase",            4,                        "0x%x", NULL },
  { "NumIds",                  4,                        "0x%x", NULL },
  { "DestinationDeviceIdBase", 4,                        "0x%x", NULL },
  { "IommuToken",              sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "Flags",                   4,                        "0x%x", NULL },
};

/** A parser for EArchCommonObjTpmDeviceInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonTpmDeviceInfoParser[] = {
  { "Tpm2DeviceBaseAddress", sizeof (UINT64),          "0x%lx", NULL        },
  { "Tpm2DeviceSize",        sizeof (UINT64),          "0x%lx", NULL        },
  { "TpmDeviceInfoToken",    sizeof (CM_OBJECT_TOKEN), "0x%p",  NULL        },
  { "VendorId",              sizeof (UINT8) * 4,       NULL,    HexDump     },
  { "MajorSpecVersion",      sizeof (UINT8),           "0x%x",  NULL        },
  { "MinorSpecVersion",      sizeof (UINT8),           "0x%x",  NULL        },
  { "FirmwareVersion1",      sizeof (UINT32),          "0x%x",  NULL        },
  { "FirmwareVersion2",      sizeof (UINT32),          "0x%x",  NULL        },
  { "Description",           SMBIOS_MAX_STRING_SIZE,   NULL,    PrintString },
  { "Characteristics",       sizeof (UINT64),          "0x%lx", NULL        },
  { "OemDefined",            sizeof (UINT32),          "0x%x",  NULL        },
};

/** A parser for EArchCommonObjPciRootPortInfo
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonObjPciRootPortInfoParser[] = {
  { "RootPortAddress",  4,                        "0x%x", NULL },
  { "RootPortPrtToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "Sun",              4,                        "0x%x", NULL }
};

/** A parser for ERROR_SOURCE_COMMON_INFO
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonErrSourceCommonInfoParser[] = {
  { "Token",                        sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "Flags",                        1,                        "0x%x", NULL },
  { "Enabled",                      1,                        "0x%x", NULL },
  { "NumberOfRecordsToPreAllocate", 4,                        "0x%x", NULL },
  { "MaxSectionPerRecord",          4,                        "0x%x", NULL },
};

/** A parser for PCI_ERROR_SOURCE_COMMON_INFO
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonPciErrSourceCommonInfoParser[] = {
  { "Common",                   sizeof (ERROR_SOURCE_COMMON_INFO),
    NULL, NULL, CmArchCommonErrSourceCommonInfoParser,
    ARRAY_SIZE (CmArchCommonErrSourceCommonInfoParser) },
  { "Bus",                      4,                                "0x%x",  NULL },
  { "Device",                   2,                                "0x%x",  NULL },
  { "Function",                 2,                                "0x%x",  NULL },
  { "DeviceControl",            2,                                "0x%x",  NULL },
  { "UncorrectableErrMask",     4,                                "0x%x",  NULL },
  { "UncorrectableErrSeverity", 4,                                "0x%x",  NULL },
  { "CorrectableErrMask",       4,                                "0x%x",  NULL },
  { "AdvancedErrCapAndControl", 4,                                "0x%x",  NULL },
};

/** A parser for GHES_COMMON_INFO
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonGhesCommonInfoParser[] = {
  { "Common",                 sizeof (ERROR_SOURCE_COMMON_INFO),
    NULL, NULL, CmArchCommonErrSourceCommonInfoParser,
    ARRAY_SIZE (CmArchCommonErrSourceCommonInfoParser) },
  { "RelatedSourceToken",     sizeof (CM_OBJECT_TOKEN),                                   "0x%p",  NULL },
  { "MaxRawDataLength",       4,                                                          "0x%x",  NULL },
  { "ErrorStatusAddress",     sizeof (EFI_ACPI_6_6_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "NotificationStructure",  sizeof (EFI_ACPI_6_6_HARDWARE_ERROR_NOTIFICATION_STRUCTURE),
    NULL, NULL, AcpiHwErrNotificationParser,
    ARRAY_SIZE (AcpiHwErrNotificationParser) },
  { "ErrorStatusBlockLength", 4,                                                          "0x%x",  NULL },
};

/** A parser for CmArchCommonObjErrSourcePciRootPortInfo
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonObjErrSourcePciRootPortInfoParser[] = {
  { "PciCommon",    sizeof (PCI_ERROR_SOURCE_COMMON_INFO),
    NULL, NULL, CmArchCommonPciErrSourceCommonInfoParser,
    ARRAY_SIZE (CmArchCommonPciErrSourceCommonInfoParser) },
  { "RootErrorCmd", 4,                                    "0x%x",NULL },
};

/** A parser for CmArchCommonObjErrSourcePciDeviceInfo
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonObjErrSourcePciDeviceInfoParser[] = {
  { "PciCommon", sizeof (PCI_ERROR_SOURCE_COMMON_INFO),
    NULL, NULL, CmArchCommonPciErrSourceCommonInfoParser,
    ARRAY_SIZE (CmArchCommonPciErrSourceCommonInfoParser) },
};

/** A parser for CmArchCommonObjErrSourcePciRootPortInfo
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonObjErrSourcePciBridgeInfoParser[] = {
  { "PciCommon",                         sizeof (PCI_ERROR_SOURCE_COMMON_INFO),
    NULL, NULL, CmArchCommonPciErrSourceCommonInfoParser,
    ARRAY_SIZE (CmArchCommonPciErrSourceCommonInfoParser) },
  { "SecondaryUncorrectableErrMask",     4,                                    "0x%x",  NULL },
  { "SecondaryUncorrectableErrSeverity", 4,                                    "0x%x",  NULL },
  { "SecondaryAdvancedCapAndControl",    4,                                    "0x%x",  NULL },
};

/** A parser for CmArchCommonObjErrSourceGenericHwInfo
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonObjErrSourceGenericHwInfoParser[] = {
  { "GhesCommon", sizeof (GHES_COMMON_INFO),
    NULL, NULL, CmArchCommonGhesCommonInfoParser,
    ARRAY_SIZE (CmArchCommonGhesCommonInfoParser) },
};

/** A parser for CmArchCommonObjErrSourceGenericHwVer2Info
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonObjErrSourceGenericHwVer2InfoParser[] = {
  { "GhesCommon",      sizeof (GHES_COMMON_INFO),
    NULL, NULL, CmArchCommonGhesCommonInfoParser,
    ARRAY_SIZE (CmArchCommonGhesCommonInfoParser) },
  { "ReadAckRegister", sizeof (EFI_ACPI_6_6_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "ReadAckPreserve", 8,                                              "0x%llx",  NULL },
  { "ReadAckWrite",    8,                                              "0x%llx",  NULL },
};

/** A parser for CmArchCommonObjEinjInstructionsInfo
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonObjEinjInstructionsInfoParser[] = {
  { "InjectionAction", 1,                                               "0x%x",   NULL },
  { "Instruction",     1,                                               "0x%x",   NULL },
  { "Flags",           1,                                               "0x%x",   NULL },
  { "RegisterRegion",  sizeof (EFI_ACPI_6_5_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "Value",           8,                                               "0x%llx", NULL },
  { "Mask",            8,                                               "0x%llx", NULL },
};

/** A parser for CmArchCommonBootErrorRegionInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonBootErrorRegionInfoParser[] = {
  { "BootErrorRegion",       8, "0x%llx", NULL },
  { "BootErrorRegionLength", 4, "0x%x",   NULL },
};

/** A parser for CmArchCommonObjErstInstructionsInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonObjErstInstructionsInfoParser[] = {
  { "SerializationAction", 1,                                               "0x%x",   NULL },
  { "Instruction",         1,                                               "0x%x",   NULL },
  { "Flags",               1,                                               "0x%x",   NULL },
  { "RegisterRegion",      sizeof (EFI_ACPI_6_6_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "Value",               8,                                               "0x%llx", NULL },
  { "Mask",                8,                                               "0x%llx", NULL },
};

/** A parser for EArchCommonObjPlatformFwInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonPlatformFwInfoParser[] = {
  { "BiosInfoToken",                     sizeof (CM_OBJECT_TOKEN),           "0x%p",   NULL        },
  { "BiosVendor",                        SMBIOS_MAX_STRING_SIZE,             NULL,     PrintString },
  { "BiosVersion",                       SMBIOS_MAX_STRING_SIZE,             NULL,     PrintString },
  { "BiosReleaseDate",                   SMBIOS_MAX_STRING_SIZE,             NULL,     PrintString },
  { "BiosSize",                          sizeof (UINT64),                    "0x%llx", NULL        },
  { "BiosCharacteristics",               sizeof (MISC_BIOS_CHARACTERISTICS), "0x%lx",  NULL        },
  { "BIOSCharacteristicsExtensionBytes", 2,                                  "0x%x",   NULL        },
  { "SystemBiosMajorRelease",            sizeof (UINT8),                     "0x%u",   NULL        },
  { "SystemBiosMinorRelease",            sizeof (UINT8),                     "0x%u",   NULL        },
  { "ECFirmwareMajorRelease",            sizeof (UINT8),                     "0x%u",   NULL        },
  { "ECFirmwareMinorRelease",            sizeof (UINT8),                     "0x%u",   NULL        },
};

/** A parser for EArchCommonObjPhysicalMemoryArray.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonPhysicalMemoryArrayParser[] = {
  { "PhysMemArrayToken",         sizeof (CM_OBJECT_TOKEN), "0x%p",  NULL },
  { "Location",                  sizeof (UINT8),           "0x%x",  NULL },
  { "Use",                       sizeof (UINT8),           "0x%x",  NULL },
  { "MemoryErrorCorrectionType", sizeof (UINT8),           "0x%x",  NULL },
  { "Size",                      sizeof (UINT64),          "0x%lx", NULL },
  { "MemoryErrorInfoToken",      sizeof (CM_OBJECT_TOKEN), "0x%p",  NULL },
  { "NumberOfMemoryDevices",     sizeof (UINT16),          "0x%u",  NULL },
};

/** A parser for EArchCommonObjMemoryDeviceInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonMemoryDeviceInfoParser[] = {
  { "MemoryDeviceInfoToken",                   sizeof (CM_OBJECT_TOKEN),                         "0x%p",  NULL        },
  { "PhysicalArrayToken",                      sizeof (CM_OBJECT_TOKEN),                         "0x%p",  NULL        },
  { "MemoryErrorInfoToken",                    sizeof (CM_OBJECT_TOKEN),                         "0x%p",  NULL        },
  { "TotalWidth",                              sizeof (UINT16),                                  "0x%u",  NULL        },
  { "DataWidth",                               sizeof (UINT16),                                  "0x%u",  NULL        },
  { "Size",                                    sizeof (UINT64),                                  "0x%lx", NULL        },
  { "FormFactor",                              sizeof (MEMORY_FORM_FACTOR),                      "0x%x",  NULL        },
  { "DeviceSet",                               sizeof (UINT8),                                   "0x%u",  NULL        },
  { "DeviceLocator",                           SMBIOS_MAX_STRING_SIZE,                           NULL,    PrintString },
  { "BankLocator",                             SMBIOS_MAX_STRING_SIZE,                           NULL,    PrintString },
  { "MemoryType",                              sizeof (MEMORY_DEVICE_TYPE),                      "0x%x",  NULL        },
  { "TypeDetail",                              sizeof (MEMORY_DEVICE_TYPE_DETAIL),               "0x%x",  NULL        },
  { "Speed",                                   sizeof (UINT32),                                  "0x%u",  NULL        },
  { "SerialNum",                               SMBIOS_MAX_STRING_SIZE,                           NULL,    PrintString },
  { "AssetTag",                                SMBIOS_MAX_STRING_SIZE,                           NULL,    PrintString },
  { "PartNum",                                 SMBIOS_MAX_STRING_SIZE,                           NULL,    PrintString },
  { "Rank",                                    sizeof (UINT8),                                   "0x%u",  NULL        },
  { "ConfiguredMemorySpeed",                   sizeof (UINT32),                                  "0x%u",  NULL        },
  { "MinVolt",                                 sizeof (UINT16),                                  "0x%u",  NULL        },
  { "MaxVolt",                                 sizeof (UINT16),                                  "0x%u",  NULL        },
  { "ConfVolt",                                sizeof (UINT16),                                  "0x%u",  NULL        },
  { "MemoryTechnology",                        sizeof (MEMORY_DEVICE_TECHNOLOGY),                "0x%x",  NULL        },
  { "MemoryOperatingModeCapability",           sizeof (MEMORY_DEVICE_OPERATING_MODE_CAPABILITY), "0x%x",  NULL        },
  { "FirmwareVersion",                         SMBIOS_MAX_STRING_SIZE,                           NULL,    PrintString },
  { "ModuleManufacturerId",                    sizeof (UINT16),                                  "0x%x",  NULL        },
  { "ModuleProductId",                         sizeof (UINT16),                                  "0x%x",  NULL        },
  { "MemorySubsystemControllerManufacturerId", sizeof (UINT16),                                  "0x%x",  NULL        },
  { "MemorySubsystemControllerProductId",      sizeof (UINT16),                                  "0x%x",  NULL        },
  { "NonVolatileSize",                         sizeof (UINT64),                                  "0x%lx", NULL        },
  { "VolatileSize",                            sizeof (UINT64),                                  "0x%lx", NULL        },
  { "CacheSize",                               sizeof (UINT64),                                  "0x%lx", NULL        },
  { "LogicalSize",                             sizeof (UINT64),                                  "0x%lx", NULL        },
  { "Pmic0ManufacturerId",                     sizeof (UINT16),                                  "0x%x",  NULL        },
  { "Pmic0RevisionNumber",                     sizeof (UINT16),                                  "0x%x",  NULL        },
  { "RcdManufacturerId",                       sizeof (UINT16),                                  "0x%x",  NULL        },
  { "RcdRevisionNumber",                       sizeof (UINT16),                                  "0x%x",  NULL        },
};

/** A parser for EArchCommonObjMemoryArrayMappedAddress.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonMemoryArrayMappedAddressParser[] = {
  { "MemoryArrayMappedAddressToken", sizeof (CM_OBJECT_TOKEN),      "0x%p",  NULL },
  { "StartingAddress",               sizeof (EFI_PHYSICAL_ADDRESS), "0x%lx", NULL },
  { "EndingAddress",                 sizeof (EFI_PHYSICAL_ADDRESS), "0x%lx", NULL },
  { "PhysMemArrayToken",             sizeof (CM_OBJECT_TOKEN),      "0x%p",  NULL },
  { "NumMemDevices",                 sizeof (UINT8),                "0x%u",  NULL },
};

/** A parser for CM_ARCH_COMMON_MEMORY_CHANNEL_DEVICE.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonMemoryChannelDeviceParser[] = {
  { "DeviceLoad",            sizeof (UINT8),           "0x%u", NULL },
  { "MemoryDeviceInfoToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
};

/** A parser for CmArchCommonProcessorSpecificBlockInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonProcessorSpecificBlockInfoParser[] = {
  { "Token",                          sizeof (CM_OBJECT_TOKEN),                    "0x%p", NULL },
  { "ProcSocketToken",                sizeof (CM_OBJECT_TOKEN),                    "0x%p", NULL },
  { "ProcArchType",                   sizeof (PROCESSOR_SPECIFIC_BLOCK_ARCH_TYPE), "0x%x", NULL },
  { "ArchProcessorSpecificDataToken", sizeof (CM_OBJECT_TOKEN),                    "0x%p", NULL },
};

/** A parser for EArchCommonObjMemoryChannelInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonMemoryChannelInfoParser[] = {
  { "MemoryChannelToken",    sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "ChannelType",           sizeof (UINT8),           "0x%x", NULL },
  { "MaximumChannelLoad",    sizeof (UINT8),           "0x%u", NULL },
  { "MemoryDeviceListToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
};

/** A parser for EArchCommonObjAdditionalInformation.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonAdditionalInformationParser[] = {
  { "AdditionalInformationToken",          sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "AdditionalInformationEntryListToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
};

/** A parser for EArchCommonObjAdditionalInformationEntry.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonAdditionalInformationEntryParser[] = {
  { "ReferencedObjectToken",      sizeof (CM_OBJECT_TOKEN), "0x%p", NULL        },
  { "ReferencedTableGeneratorId", sizeof (UINT32),          "0x%x", NULL        },
  { "ReferencedOffset",           sizeof (UINT8),           "0x%x", NULL        },
  { "EntryString",                SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "ValueToken",                 sizeof (CM_OBJECT_TOKEN), "0x%p", NULL        },
};

/** A parser for EArchCommonObjAdditionalInformationValue.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonAdditionalInformationValueParser[] = {
  { "Len",   sizeof (UINT8),                               "0x%x", NULL    },
  { "Value", SMBIOS_MAX_ADDITIONAL_INFORMATION_VALUE_SIZE, NULL,   HexDump },
};

/** A parser for EArchCommonObjOemStringsInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonOemStringsInfoParser[] = {
  { "OemStringsInfoToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "StringListToken",     sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
};

/** A parser for EArchCommonObjOemString.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonOemStringParser[] = {
  { "String", SMBIOS_MAX_STRING_SIZE, NULL, PrintString },
};

/** A parser for EArchCommonObjPortConnectorInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonPortConnectorInfoParser[] = {
  { "PortConnectorInfoToken",      sizeof (CM_OBJECT_TOKEN), "0x%p", NULL        },
  { "InternalReferenceDesignator", SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "InternalConnectorType",       sizeof (UINT8),           "0x%x", NULL        },
  { "ExternalReferenceDesignator", SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "ExternalConnectorType",       sizeof (UINT8),           "0x%x", NULL        },
  { "PortType",                    sizeof (UINT8),           "0x%x", NULL        },
};

/** A parser for EArchCommonObjGroupAssociationInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonGroupAssociationInfoParser[] = {
  { "GroupAssociationInfoToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL        },
  { "GroupItemListToken",        sizeof (CM_OBJECT_TOKEN), "0x%p", NULL        },
  { "GroupName",                 SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
};

/** A parser for EArchCommonObjGroupAssociationItem.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonGroupAssociationItemParser[] = {
  { "ReferencedObjectToken",      sizeof (CM_OBJECT_TOKEN),           "0x%p", NULL },
  { "ReferencedTableGeneratorId", sizeof (SMBIOS_TABLE_GENERATOR_ID), "0x%x", NULL },
};

/** A parser for EArchCommonObjFirmwareInventoryInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonFirmwareInventoryInfoParser[] = {
  { "FirmwareInventoryInfoToken",   sizeof (CM_OBJECT_TOKEN),          "0x%p",  NULL        },
  { "FirmwareComponentName",        SMBIOS_MAX_STRING_SIZE,            NULL,    PrintString },
  { "FirmwareVersion",              SMBIOS_MAX_STRING_SIZE,            NULL,    PrintString },
  { "FirmwareVersionFormat",        sizeof (UINT8),                    "0x%x",  NULL        },
  { "FirmwareId",                   SMBIOS_MAX_STRING_SIZE,            NULL,    PrintString },
  { "FirmwareIdFormat",             sizeof (UINT8),                    "0x%x",  NULL        },
  { "ReleaseDate",                  SMBIOS_MAX_STRING_SIZE,            NULL,    PrintString },
  { "Manufacturer",                 SMBIOS_MAX_STRING_SIZE,            NULL,    PrintString },
  { "LowestSupportedVersion",       SMBIOS_MAX_STRING_SIZE,            NULL,    PrintString },
  { "ImageSize",                    sizeof (UINT64),                   "0x%lx", NULL        },
  { "Characteristics",              sizeof (FIRMWARE_CHARACTERISTICS), NULL,    HexDump     },
  { "State",                        sizeof (UINT8),                    "0x%x",  NULL        },
  { "AssociatedComponentListToken", sizeof (CM_OBJECT_TOKEN),          "0x%p",  NULL        },
};

/** A parser for EArchCommonObjFirmwareInventoryComponent.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonFirmwareInventoryComponentParser[] = {
  { "ReferencedObjectToken",      sizeof (CM_OBJECT_TOKEN),           "0x%p", NULL },
  { "ReferencedTableGeneratorId", sizeof (SMBIOS_TABLE_GENERATOR_ID), "0x%x", NULL },
};

/** A parser for EArchCommonObjStringPropertyInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonStringPropertyInfoParser[] = {
  { "ReferencedObjectToken",      sizeof (CM_OBJECT_TOKEN),           "0x%p", NULL        },
  { "ReferencedTableGeneratorId", sizeof (SMBIOS_TABLE_GENERATOR_ID), "0x%x", NULL        },
  { "StringPropertyId",           sizeof (UINT16),                    "0x%x", NULL        },
  { "PropertyString",             SMBIOS_MAX_STRING_SIZE,             NULL,   PrintString },
};

/** A parser for EArchCommonObjBiosLanguageInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonBiosLanguageInfoParser[] = {
  { "BiosLanguageInfoToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "LanguageListToken",     sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "Flags",                 sizeof (UINT8),           "0x%x", NULL },
  { "CurrentLanguage",       sizeof (UINT8),           "0x%x", NULL },
};

/** A parser for EArchCommonObjBiosLanguage.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonBiosLanguageParser[] = {
  { "Language", SMBIOS_MAX_STRING_SIZE, NULL, PrintString },
};

/** A parser for EArchCommonObjSystemBootInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonSystemBootInfoParser[] = {
  { "SystemBootInfoToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "BootStatus",          sizeof (UINT8),           "0x%x", NULL },
};

/** A parser for EArchCommonObjOnboardDeviceInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonOnboardDeviceInfoParser[] = {
  { "OnboardDeviceInfoToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL        },
  { "ReferenceDesignation",   SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "DeviceType",             sizeof (UINT8),           "0x%x", NULL        },
  { "DeviceTypeInstance",     sizeof (UINT8),           "0x%x", NULL        },
  { "SegmentGroupNum",        sizeof (UINT16),          "0x%x", NULL        },
  { "BusNum",                 sizeof (UINT8),           "0x%x", NULL        },
  { "DevFuncNum",             sizeof (UINT8),           "0x%x", NULL        },
};

/** A parser for EArchCommonObjIpmiDeviceInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonIpmiDeviceInfoParser[] = {
  { "IpmiDeviceInfoToken",              sizeof (CM_OBJECT_TOKEN), "0x%p",  NULL },
  { "InterfaceType",                    sizeof (UINT8),           "0x%x",  NULL },
  { "IpmiSpecificationRevision",        sizeof (UINT8),           "0x%x",  NULL },
  { "I2cTargetAddress",                 sizeof (UINT8),           "0x%x",  NULL },
  { "NvStorageDeviceAddress",           sizeof (UINT8),           "0x%x",  NULL },
  { "BaseAddress",                      sizeof (UINT64),          "0x%lx", NULL },
  { "BaseAddressModifierInterruptInfo", sizeof (UINT8),           "0x%x",  NULL },
  { "InterruptNumber",                  sizeof (UINT8),           "0x%x",  NULL },
};

/** A parser for EArchCommonObjSmc91xInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonSmc91xInfoParser[] = {
  { "BaseAddress",       8, "0x%llx", NULL },
  { "BaseAddressLength", 8, "0x%llx", NULL },
  { "Interrupt",
    sizeof (CM_ARCH_COMMON_GENERIC_INTERRUPT),
    NULL,
    NULL,
    CmArchCommonGenericInterruptParser,
    ARRAY_SIZE (CmArchCommonGenericInterruptParser) }
};

/** A parser for EArchCommonObjVirtioMmioDeviceInfo.

  Extended and generic interrupts have the same layout, so the generic
  interrupt parser is reused.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonVirtioMmioDeviceInfoParser[] = {
  { "BaseAddress",       8,                "0x%llx", NULL },
  { "BaseAddressLength", 8,                "0x%llx", NULL },
  { "Interrupt",
    sizeof (CM_ARCH_COMMON_EXTENDED_INTERRUPT),
    NULL,
    NULL,
    CmArchCommonGenericInterruptParser,
    ARRAY_SIZE (CmArchCommonGenericInterruptParser) },
  { "CacheCoherent",     sizeof (BOOLEAN), "0x%x",   NULL }
};

/** A parser for EArchCommonObjSystemPowerSupplyInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonSystemPowerSupplyInfoParser[] = {
  { "PowerSupplyInfoToken",       sizeof (CM_OBJECT_TOKEN), "0x%p", NULL        },
  { "InputVoltageProbeToken",     sizeof (CM_OBJECT_TOKEN), "0x%p", NULL        },
  { "CoolingDeviceToken",         sizeof (CM_OBJECT_TOKEN), "0x%p", NULL        },
  { "InputCurrentProbeToken",     sizeof (CM_OBJECT_TOKEN), "0x%p", NULL        },
  { "PowerUnitGroup",             sizeof (UINT8),           "0x%x", NULL        },
  { "Location",                   SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "DeviceName",                 SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "Manufacturer",               SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "SerialNumber",               SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "AssetTagNumber",             SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "ModelPartNumber",            SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "RevisionLevel",              SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "MaxPowerCapacity",           sizeof (UINT16),          "0x%x", NULL        },
  { "PowerSupplyCharacteristics", sizeof (UINT16),          "0x%x", NULL        },
};

/** A parser for EArchCommonObjSystemSlotInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonSystemSlotInfoParser[] = {
  { "SystemSlotInfoToken",  sizeof (CM_OBJECT_TOKEN), "0x%p", NULL        },
  { "PeerGroupListToken",   sizeof (CM_OBJECT_TOKEN), "0x%p", NULL        },
  { "SlotDesignation",      SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "SlotType",             sizeof (UINT8),           "0x%x", NULL        },
  { "SlotDataBusWidth",     sizeof (UINT8),           "0x%x", NULL        },
  { "CurrentUsage",         sizeof (UINT8),           "0x%x", NULL        },
  { "SlotLength",           sizeof (UINT8),           "0x%x", NULL        },
  { "SlotId",               sizeof (UINT16),          "0x%x", NULL        },
  { "SlotCharacteristics1", sizeof (UINT8),           "0x%x", NULL        },
  { "SlotCharacteristics2", sizeof (UINT8),           "0x%x", NULL        },
  { "SegmentGroupNum",      sizeof (UINT16),          "0x%x", NULL        },
  { "BusNum",               sizeof (UINT8),           "0x%x", NULL        },
  { "DevFuncNum",           sizeof (UINT8),           "0x%x", NULL        },
  { "DataBusWidth",         sizeof (UINT8),           "0x%x", NULL        },
  { "SlotInformation",      sizeof (UINT8),           "0x%x", NULL        },
  { "SlotPhysicalWidth",    sizeof (UINT8),           "0x%x", NULL        },
  { "SlotPitch",            sizeof (UINT16),          "0x%x", NULL        },
  { "SlotHeight",           sizeof (UINT8),           "0x%x", NULL        },
};

/** A parser for EArchCommonObjSystemSlotPeerInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonSystemSlotPeerInfoParser[] = {
  { "SegmentGroupNum", sizeof (UINT16), "0x%x", NULL },
  { "BusNum",          sizeof (UINT8),  "0x%x", NULL },
  { "DevFuncNum",      sizeof (UINT8),  "0x%x", NULL },
  { "DataBusWidth",    sizeof (UINT8),  "0x%x", NULL },
};

/** A parser for EArchCommonObjMemoryDeviceMappedAddress.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonMemoryDeviceMappedAddressParser[] = {
  { "MemoryDeviceMappedAddressToken", sizeof (CM_OBJECT_TOKEN),      "0x%p",  NULL },
  { "StartingAddress",                sizeof (EFI_PHYSICAL_ADDRESS), "0x%lx", NULL },
  { "EndingAddress",                  sizeof (EFI_PHYSICAL_ADDRESS), "0x%lx", NULL },
  { "MemoryDeviceInfoToken",          sizeof (CM_OBJECT_TOKEN),      "0x%p",  NULL },
  { "MemoryArrayMappedAddressToken",  sizeof (CM_OBJECT_TOKEN),      "0x%p",  NULL },
  { "PartitionRowPosition",           sizeof (UINT8),                "0x%u",  NULL },
  { "InterleavePosition",             sizeof (UINT8),                "0x%u",  NULL },
  { "InterleavedDataDepth",           sizeof (UINT8),                "0x%u",  NULL },
};

/** A parser for EArchCommonObjCoolingDeviceInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonCoolingDeviceInfoParser[] = {
  { "Token",                 sizeof (CM_OBJECT_TOKEN),          "0x%p", NULL        },
  { "TemperatureProbeToken", sizeof (CM_OBJECT_TOKEN),          "0x%p", NULL        },
  { "DeviceTypeAndStatus",   sizeof (MISC_COOLING_DEVICE_TYPE), "0x%x", NULL        },
  { "CoolingUnitGroup",      sizeof (UINT8),                    "0x%x", NULL        },
  { "OEMDefined",            sizeof (UINT32),                   "0x%x", NULL        },
  { "NominalSpeed",          sizeof (UINT16),                   "0x%x", NULL        },
  { "Description",           SMBIOS_MAX_STRING_SIZE,            NULL,   PrintString },
};

/** A parser for EArchCommonObjTemperatureProbeInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonTemperatureProbeInfoParser[] = {
  { "TemperatureProbeToken", sizeof (CM_OBJECT_TOKEN),                 "0x%p", NULL        },
  { "Description",           SMBIOS_MAX_STRING_SIZE,                   NULL,   PrintString },
  { "LocationAndStatus",     sizeof (MISC_TEMPERATURE_PROBE_LOCATION), "0x%x", NULL        },
  { "MaximumValue",          sizeof (UINT16),                          "0x%x", NULL        },
  { "MinimumValue",          sizeof (UINT16),                          "0x%x", NULL        },
  { "Resolution",            sizeof (UINT16),                          "0x%x", NULL        },
  { "Tolerance",             sizeof (UINT16),                          "0x%x", NULL        },
  { "Accuracy",              sizeof (UINT16),                          "0x%x", NULL        },
  { "OEMDefined",            sizeof (UINT32),                          "0x%x", NULL        },
  { "NominalValue",          sizeof (UINT16),                          "0x%x", NULL        },
};

/** A parser for EArchCommonObjVoltageProbeInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonVoltageProbeInfoParser[] = {
  { "VoltageProbeToken", sizeof (CM_OBJECT_TOKEN),             "0x%p", NULL        },
  { "Description",       SMBIOS_MAX_STRING_SIZE,               NULL,   PrintString },
  { "LocationAndStatus", sizeof (MISC_VOLTAGE_PROBE_LOCATION), "0x%x", NULL        },
  { "MaximumValue",      sizeof (UINT16),                      "0x%x", NULL        },
  { "MinimumValue",      sizeof (UINT16),                      "0x%x", NULL        },
  { "Resolution",        sizeof (UINT16),                      "0x%x", NULL        },
  { "Tolerance",         sizeof (UINT16),                      "0x%x", NULL        },
  { "Accuracy",          sizeof (UINT16),                      "0x%x", NULL        },
  { "OEMDefined",        sizeof (UINT32),                      "0x%x", NULL        },
  { "NominalValue",      sizeof (UINT16),                      "0x%x", NULL        },
};

/** A parser for EArchCommonObjElectricalCurrentProbeInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonElectricalCurrentProbeInfoParser[] = {
  { "ElectricalCurrentProbeToken", sizeof (CM_OBJECT_TOKEN),                        "0x%p", NULL        },
  { "Description",                 SMBIOS_MAX_STRING_SIZE,                          NULL,   PrintString },
  { "LocationAndStatus",           sizeof (MISC_ELECTRICAL_CURRENT_PROBE_LOCATION), "0x%x", NULL        },
  { "MaximumValue",                sizeof (UINT16),                                 "0x%x", NULL        },
  { "MinimumValue",                sizeof (UINT16),                                 "0x%x", NULL        },
  { "Resolution",                  sizeof (UINT16),                                 "0x%x", NULL        },
  { "Tolerance",                   sizeof (UINT16),                                 "0x%x", NULL        },
  { "Accuracy",                    sizeof (UINT16),                                 "0x%x", NULL        },
  { "OEMDefined",                  sizeof (UINT32),                                 "0x%x", NULL        },
  { "NominalValue",                sizeof (UINT16),                                 "0x%x", NULL        },
};

/** A parser for EArchCommonObjSystemResetInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonSystemResetInfoParser[] = {
  { "SystemResetToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "Capabilities",     sizeof (UINT8),           "0x%x", NULL },
  { "ResetCount",       sizeof (UINT16),          "0x%x", NULL },
  { "ResetLimit",       sizeof (UINT16),          "0x%x", NULL },
  { "TimerInterval",    sizeof (UINT16),          "0x%x", NULL },
  { "Timeout",          sizeof (UINT16),          "0x%x", NULL },
};

/** A parser for EArchCommonObjSystemInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonSystemInfoParser[] = {
  { "SystemInfoToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL        },
  { "Manufacturer",    SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "ProductName",     SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "Version",         SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "SerialNum",       SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "Uuid",            sizeof (GUID),            NULL,   PrintGuid   },
  { "WakeUpType",      sizeof (UINT8),           "0x%x", NULL        },
  { "SkuNum",          SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "Family",          SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
};

/** A parser for EArchCommonObjSystemEnclosureInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonSystemEnclosureInfoParser[] = {
  { "SystemEnclosureToken",      sizeof (CM_OBJECT_TOKEN), "0x%p", NULL        },
  { "Manufacturer",              SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "Type",                      sizeof (UINT8),           "0x%x", NULL        },
  { "Version",                   SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "SerialNum",                 SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "AssetTag",                  SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "BootUpState",               sizeof (UINT8),           "0x%x", NULL        },
  { "PowerSupplyState",          sizeof (UINT8),           "0x%x", NULL        },
  { "ThermalState",              sizeof (UINT8),           "0x%x", NULL        },
  { "SecurityStatus",            sizeof (UINT8),           "0x%x", NULL        },
  { "OemDefined",                sizeof (UINT32),          "0x%x", NULL        },
  { "Height",                    sizeof (UINT8),           "0x%x", NULL        },
  { "NumberOfPowerCords",        sizeof (UINT8),           "0x%x", NULL        },
  { "ContainedElementListToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL        },
  { "SkuNum",                    SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "RackType",                  sizeof (UINT8),           "0x%x", NULL        },
  { "RackHeight",                sizeof (UINT8),           "0x%x", NULL        },
};

/** A parser for EArchCommonObjEnclosureElement.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonEnclosureElementParser[] = {
  { "ContainedElementType",    sizeof (UINT8), "0x%x", NULL },
  { "ContainedElementMinimum", sizeof (UINT8), "%u",   NULL },
  { "ContainedElementMaximum", sizeof (UINT8), "%u",   NULL },
};

/** A parser for EArchCommonObjMsctMaxPhysicalAddrInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonMsctMaxPhysicalAddrInfoParser[] = {
  { "MaxPhysicalAddress", 8, "0x%llx", NULL }
};

/** A parser for EArchCommonObjBaseboardContainedObject.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonBaseboardContainedObjectParser[] = {
  { "ContainedObjectToken", sizeof (CM_OBJECT_TOKEN),           "0x%p", NULL },
  { "GeneratorId",          sizeof (SMBIOS_TABLE_GENERATOR_ID), "0x%x", NULL },
};

/** A parser for EArchCommonObjBaseboardInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonBaseboardInfoParser[] = {
  { "BaseboardInfoToken",       sizeof (CM_OBJECT_TOKEN), "0x%p", NULL        },
  { "ChassisToken",             sizeof (CM_OBJECT_TOKEN), "0x%p", NULL        },
  { "ContainedObjectListToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL        },
  { "Manufacturer",             SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "ProductName",              SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "Version",                  SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "SerialNum",                SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "AssetTag",                 SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "FeatureFlag",              sizeof (UINT8),           "0x%x", NULL        },
  { "LocationInChassis",        SMBIOS_MAX_STRING_SIZE,   NULL,   PrintString },
  { "BoardType",                sizeof (UINT8),           "0x%x", NULL        },
};

/** A parser for EArchCommonObjMchiInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonMchiInfoParser[] = {
  { "Token",              sizeof (CM_OBJECT_TOKEN),        "0x%p", NULL },
  { "InterfaceType",      sizeof (MC_HOST_INTERFACE_TYPE), "0x%x", NULL },
  { "InterfaceDataToken", sizeof (CM_OBJECT_TOKEN),        "0x%p", NULL },
  { "ProtocolTokenArray", sizeof (CM_ARCH_COMMON_OBJ_REF), "0x%p", NULL },
};

/** A parser for EArchCommonObjMchiMctpDataInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonMchiMctpDataInfoParser[] = {
  { "MmbiCapDesPointer", sizeof (UINT64), "0x%lx", NULL },
};

/** A parser for EArchCommonObjMchiNetworkDataInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonMchiNetworkDataInfoParser[] = {
  { "DeviceType",      sizeof (UINT8),           "0x%x", NULL },
  { "DeviceDataToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
};

/** A parser for EArchCommonObjMchiProtocolInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonMchiProtocolInfoParser[] = {
  { "ProtocolType",      sizeof (MC_HOST_INTERFACE_TYPE), "0x%x", NULL },
  { "ProtocolDataToken", sizeof (CM_OBJECT_TOKEN),        "0x%p", NULL },
};

/** A parser for EArchCommonObjMchiProtocolMctpDataInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonMchiProtocolMctpDataInfoParser[] = {
  { "Version",         sizeof (UINT16),                 "0x%x", NULL },
  { "LinkLayerType",   sizeof (MC_HOST_INTERFACE_TYPE), "0x%x", NULL },
  { "Instance",        sizeof (UINT32),                 "0x%x", NULL },
  { "Characteristics", sizeof (UINT32),                 "0x%x", NULL },
};

/** A parser for EArchCommonObjMchiProtocolRedfishOverIpDataInfo
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonMchiProtocolRedfishOverIpDataInfoParser[] = {
  { "ServiceUuid",            sizeof (EFI_GUID),   "0x%g", NULL        },
  { "HostIpAssignType",       sizeof (UINT8),      "0x%x", NULL        },
  { "HostIpAddressFormat",    sizeof (UINT8),      "0x%x", NULL        },
  { "HostIpAddress",          sizeof (UINT8) * 16, NULL,   HexDump     },
  { "HostIpMask",             sizeof (UINT8) * 16, NULL,   HexDump     },
  { "ServiceIpDiscoveryType", sizeof (UINT8),      "0x%x", NULL        },
  { "ServiceIpAddressFormat", sizeof (UINT8),      "0x%x", NULL        },
  { "ServiceIpAddress",       sizeof (UINT8) * 16, NULL,   HexDump     },
  { "ServiceIpMask",          sizeof (UINT8) * 16, NULL,   HexDump     },
  { "ServiceIpPort",          sizeof (UINT16),     "0x%x", NULL        },
  { "ServiceVlanId",          sizeof (UINT32),     "0x%x", NULL        },
  { "Hostname",               MAX_UINT8 - 0x5B,    NULL,   PrintString },
};

/** A parser for EArchCommonObjMchiNetworkDeviceDescUsbInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonMchiNetworkDeviceDescUsbInfoParser[] = {
  { "Version",         sizeof (UINT16),                "0x%x", NULL        },
  { "VendorId",        sizeof (UINT16),                "0x%x", NULL        },
  { "ProductId",       sizeof (UINT16),                "0x%x", NULL        },
  { "SerialNumberStr", SMBIOS_MAX_STRING_SIZE_REDUCED, NULL,   PrintString },
  { "MacAddress",      sizeof (UINT8) * 6,             NULL,   HexDump     },
  { "Characteristic",  sizeof (UINT16),                "0x%x", NULL        },
  { "IpmiToken",       sizeof (CM_OBJECT_TOKEN),       "0x%p", NULL        },
};

/** A parser for EArchCommonObjMchiNetworkDeviceDescPciInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonMchiNetworkDeviceDescPciInfoParser[] = {
  { "Version",           sizeof (UINT16),          "0x%x", NULL    },
  { "VendorId",          sizeof (UINT16),          "0x%x", NULL    },
  { "DeviceId",          sizeof (UINT16),          "0x%x", NULL    },
  { "SubSystemVendorId", sizeof (UINT16),          "0x%x", NULL    },
  { "SubSystemId",       sizeof (UINT16),          "0x%x", NULL    },
  { "MacAddress",        sizeof (UINT8) * 6,       NULL,   HexDump },
  { "Segment",           sizeof (UINT16),          "0x%x", NULL    },
  { "Bus",               sizeof (UINT8),           "0x%x", NULL    },
  { "Function",          sizeof (UINT8),           "0x%x", NULL    },
  { "Characteristic",    sizeof (UINT16),          "0x%x", NULL    },
  { "IpmiToken",         sizeof (CM_OBJECT_TOKEN), "0x%p", NULL    },
};

/** A parser for EArchCommonObjRas2PccInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmArchCommonRas2PccInfoParser[] = {
  { "PccSubspaceType",  sizeof (UINT8),           "0x%x", NULL },
  { "PccSubspaceToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "FeatureType",      sizeof (UINT8),           "0x%x", NULL },
  { "InstanceToken",    sizeof (CM_OBJECT_TOKEN), "0x%p", NULL }
};

/** A parser for Arch Common namespace objects.
*/
STATIC CONST CM_OBJ_PARSER_ARRAY  ArchCommonNamespaceObjectParser[] = {
  CM_PARSER_ADD_OBJECT_RESERVED (EArchCommonObjReserved),
  CM_PARSER_ADD_OBJECT (EArchCommonObjPowerManagementProfileInfo,       CmArchCommonPowerManagementProfileInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjSerialPortInfo,                   CmArchCommonSerialPortInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjConsolePortInfo,                  CmArchCommonSerialPortInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjSerialDebugPortInfo,              CmArchCommonSerialPortInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjHypervisorVendorIdentity,         CmArchCommonHypervisorVendorIdentityParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjFixedFeatureFlags,                CmArchCommonFixedFeatureFlagsParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjCmRef,                            CmArchCommonObjRefParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjPciConfigSpaceInfo,               CmArchCommonPciConfigSpaceInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjPciAddressMapInfo,                CmArchCommonPciAddressMapInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjPciInterruptMapInfo,              CmArchCommonPciInterruptMapInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjMemoryAffinityInfo,               CmArchCommonMemoryAffinityInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjDeviceHandleAcpi,                 CmArchCommonDeviceHandleAcpiParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjDeviceHandlePci,                  CmArchCommonDeviceHandlePciParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjGenericInitiatorAffinityInfo,     CmArchCommonGenericInitiatorAffinityInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjLpiInfo,                          CmArchCommonLpiInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjProcHierarchyInfo,                CmArchCommonProcHierarchyInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjCacheInfo,                        CmArchCommonCacheInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjCpcInfo,                          CmArchCommonCpcInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjPccSubspaceType0Info,             CmArchCommonPccSubspaceType0InfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjPccSubspaceType1Info,             CmArchCommonPccSubspaceType1InfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjPccSubspaceType2Info,             CmArchCommonPccSubspaceType2InfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjPccSubspaceType3Info,             CmArchCommonPccSubspaceType34InfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjPccSubspaceType4Info,             CmArchCommonPccSubspaceType34InfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjPccSubspaceType5Info,             CmArchCommonPccSubspaceType5InfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjPsdInfo,                          CmArchCommonPsdInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjTpm2InterfaceInfo,                CmArchCommonTpm2InterfaceInfo),
  CM_PARSER_ADD_OBJECT (EArchCommonObjSpmiInterfaceInfo,                CmArchCommonSpmiInterfaceInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjSpmiInterruptDeviceInfo,          CmArchCommonSpmiInterruptDeviceInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjCstInfo,                          CmArchCommonCstInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjCsdInfo,                          CmArchCommonCsdInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjPctInfo,                          CmArchCommonPctInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjPssInfo,                          CmArchCommonPssInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjPpcInfo,                          CmArchCommonPpcInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjStaInfo,                          CmArchCommonStaInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjMemoryRangeDescriptor,            CmArchCommonObjMemoryRangeDescriptor),
  CM_PARSER_ADD_OBJECT (EArchCommonObjGenericDbg2DeviceInfo,            CmArchCommonObjDbg2DeviceInfo),
  CM_PARSER_ADD_OBJECT (EArchCommonObjCxlHostBridgeInfo,                CmArchCommonObjCxlHostBridgeInfo),
  CM_PARSER_ADD_OBJECT (EArchCommonObjCxlFixedMemoryWindowInfo,         CmArchCommonObjCxlFixedMemoryWindowInfo),
  CM_PARSER_ADD_OBJECT (EArchCommonObjProximityDomainInfo,              CmArchCommonProximityDomainInfo),
  CM_PARSER_ADD_OBJECT (EArchCommonObjProximityDomainRelationInfo,      CmArchCommonProximityDomainRelationInfo),
  CM_PARSER_ADD_OBJECT (EArchCommonObjSystemLocalityInfo,               CmArchCommonSystemLocalityInfo),
  CM_PARSER_ADD_OBJECT (EArchCommonObjMemoryProximityDomainAttrInfo,    CmArchCommonMemoryProximityDomainAttrInfo),
  CM_PARSER_ADD_OBJECT (EArchCommonObjMemoryLatBwInfo,                  CmArchCommonMemoryLatBwInfo),
  CM_PARSER_ADD_OBJECT (EArchCommonObjMemoryCacheInfo,                  CmArchCommonMemoryCacheInfo),
  CM_PARSER_ADD_OBJECT (EArchCommonObjSpcrInfo,                         CmArchCommonObjSpcrInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjTpmDeviceInfo,                    CmArchCommonTpmDeviceInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjMcfgPciConfigSpaceInfo,           CmArchCommonPciConfigSpaceInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjPciRootPortInfo,                  CmArchCommonObjPciRootPortInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjErrSourcePciRootPortInfo,         CmArchCommonObjErrSourcePciRootPortInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjErrSourcePciDeviceInfo,           CmArchCommonObjErrSourcePciDeviceInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjErrSourcePciBridgeInfo,           CmArchCommonObjErrSourcePciBridgeInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjErrSourceGenericHwInfo,           CmArchCommonObjErrSourceGenericHwInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjErrSourceGenericHwVer2Info,       CmArchCommonObjErrSourceGenericHwVer2InfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjEinjInstructionsInfo,             CmArchCommonObjEinjInstructionsInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjPlatformFwInfo,                   CmArchCommonPlatformFwInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjPhysicalMemoryArray,              CmArchCommonPhysicalMemoryArrayParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjMemoryDeviceInfo,                 CmArchCommonMemoryDeviceInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjMemoryArrayMappedAddress,         CmArchCommonMemoryArrayMappedAddressParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjCoolingDeviceInfo,                CmArchCommonCoolingDeviceInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjTemperatureProbeInfo,             CmArchCommonTemperatureProbeInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjVoltageProbeInfo,                 CmArchCommonVoltageProbeInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjElectricalCurrentProbeInfo,       CmArchCommonElectricalCurrentProbeInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjSystemResetInfo,                  CmArchCommonSystemResetInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjMemoryDeviceMappedAddress,        CmArchCommonMemoryDeviceMappedAddressParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjMemoryChannelInfo,                CmArchCommonMemoryChannelInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjMemoryChannelDevice,              CmArchCommonMemoryChannelDeviceParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjProcessorSpecificBlockInfo,       CmArchCommonProcessorSpecificBlockInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjSystemInfo,                       CmArchCommonSystemInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjAdditionalInformation,            CmArchCommonAdditionalInformationParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjAdditionalInformationEntry,       CmArchCommonAdditionalInformationEntryParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjAdditionalInformationValue,       CmArchCommonAdditionalInformationValueParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjSystemEnclosureInfo,              CmArchCommonSystemEnclosureInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjEnclosureElement,                 CmArchCommonEnclosureElementParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjBaseboardInfo,                    CmArchCommonBaseboardInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjBaseboardContainedObject,         CmArchCommonBaseboardContainedObjectParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjMsctMaxPhysicalAddrInfo,          CmArchCommonMsctMaxPhysicalAddrInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjMchiInfo,                         CmArchCommonMchiInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjMchiMctpDataInfo,                 CmArchCommonMchiMctpDataInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjMchiNetworkDataInfo,              CmArchCommonMchiNetworkDataInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjMchiProtocolInfo,                 CmArchCommonMchiProtocolInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjMchiProtocolMctpDataInfo,         CmArchCommonMchiProtocolMctpDataInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjMchiProtocolRedfishOverIpDataInfo,CmArchCommonMchiProtocolRedfishOverIpDataInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjMchiNetworkDeviceDescUsbInfo,     CmArchCommonMchiNetworkDeviceDescUsbInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjMchiNetworkDeviceDescPciInfo,     CmArchCommonMchiNetworkDeviceDescPciInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjBiosLanguageInfo,                 CmArchCommonBiosLanguageInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjBiosLanguage,                     CmArchCommonBiosLanguageParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjSystemBootInfo,                   CmArchCommonSystemBootInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjOnboardDeviceInfo,                CmArchCommonOnboardDeviceInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjBootErrorRegionInfo,              CmArchCommonBootErrorRegionInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjErstInstructionsInfo,             CmArchCommonObjErstInstructionsInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjIpmiDeviceInfo,                   CmArchCommonIpmiDeviceInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjSystemPowerSupplyInfo,            CmArchCommonSystemPowerSupplyInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjSystemSlotInfo,                   CmArchCommonSystemSlotInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjSystemSlotPeerInfo,               CmArchCommonSystemSlotPeerInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjOemStringsInfo,                   CmArchCommonOemStringsInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjOemString,                        CmArchCommonOemStringParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjPortConnectorInfo,                CmArchCommonPortConnectorInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjSmc91xInfo,                       CmArchCommonSmc91xInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjGroupAssociationInfo,             CmArchCommonGroupAssociationInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjGroupAssociationItem,             CmArchCommonGroupAssociationItemParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjVirtioMmioDeviceInfo,             CmArchCommonVirtioMmioDeviceInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjFirmwareInventoryInfo,            CmArchCommonFirmwareInventoryInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjFirmwareInventoryComponent,       CmArchCommonFirmwareInventoryComponentParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjRas2PccInfo,                      CmArchCommonRas2PccInfoParser),
  CM_PARSER_ADD_OBJECT (EArchCommonObjStringPropertyInfo,               CmArchCommonStringPropertyInfoParser),
  CM_PARSER_ADD_OBJECT_RESERVED (EArchCommonObjMax)
};

/** A parser for Arm namespace objects.
*/
STATIC CONST CM_OBJ_PARSER_ARRAY  ArmNamespaceObjectParser[] = {
  CM_PARSER_ADD_OBJECT_RESERVED (EArmObjReserved),
  CM_PARSER_ADD_OBJECT (EArmObjBootArchInfo,                    CmArmBootArchInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjGicCInfo,                        CmArmGicCInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjGicDInfo,                        CmArmGicDInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjGicMsiFrameInfo,                 CmArmGicMsiFrameInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjGicRedistributorInfo,            CmArmGicRedistInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjGicItsInfo,                      CmArmGicItsInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjGenericTimerInfo,                CmArmGenericTimerInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjPlatformGTBlockInfo,             CmArmGTBlockInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjGTBlockTimerFrameInfo,           CmArmGTBlockTimerFrameInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjPlatformGenericWatchdogInfo,     CmArmGenericWatchdogInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjItsGroup,                        CmArmItsGroupNodeParser),
  CM_PARSER_ADD_OBJECT (EArmObjNamedComponent,                  CmArmNamedComponentNodeParser),
  CM_PARSER_ADD_OBJECT (EArmObjRootComplex,                     CmArmRootComplexNodeParser),
  CM_PARSER_ADD_OBJECT (EArmObjSmmuV1SmmuV2,                    CmArmSmmuV1SmmuV2NodeParser),
  CM_PARSER_ADD_OBJECT (EArmObjSmmuV3,                          CmArmSmmuV3NodeParser),
  CM_PARSER_ADD_OBJECT (EArmObjPmcg,                            CmArmPmcgNodeParser),
  CM_PARSER_ADD_OBJECT (EArmObjGicItsIdentifierArray,           CmArmGicItsIdentifierParser),
  CM_PARSER_ADD_OBJECT (EArmObjIdMappingArray,                  CmArmIdMappingParser),
  CM_PARSER_ADD_OBJECT (EArmObjSmmuInterruptArray,              CmArchCommonGenericInterruptParser),
  CM_PARSER_ADD_OBJECT (EArmObjCmnInfo,                         CmArmCmnInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjRmr,                             CmArmRmrInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjMemoryRangeDescriptor,           CmArmMemoryRangeDescriptorInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjEtInfo,                          CmArmEtInfo),
  CM_PARSER_ADD_OBJECT (EArmObjDmcPmuSocketInfo,                CmArmDmcPmuSocketInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjDmcPmuRegInfo,                   CmArmDmcPmuRegInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjProcessorSpecificBlockInfo,      CmArmProcessorSpecificBlockInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjProcessorSpecificSubDataArchInfo,CmArmProcessorSpecificSubDataArchInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjCoresightPmuInfo,                CmArmCoresightPmuInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjGicIrsInfo,                      CmArmGicIrsInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjGicItsV5Info,                    CmArmGicItsV5InfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjGicItsV5TranslateFrameInfo,      CmArmGicItsV5TranslateFrameInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjGicIwbInfo,                      CmArmGicIwbInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjBmuRegInfo,                      CmArmBmuRegInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjPl050Info,                       CmArmPl050InfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjScmiDeviceInfo,                  CmArmScmiDeviceInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjScmiPccTransportInfo,            CmArmScmiPccTransportInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjScmiProtocolInfo,                CmArmScmiProtocolInfoParser),
  CM_PARSER_ADD_OBJECT (EArmObjAestProcessorNode,               CmArmAestProcessorNodeParser),
  CM_PARSER_ADD_OBJECT (EArmObjAestBitmapArray,                 CmArmAestBitmapWordParser),
  CM_PARSER_ADD_OBJECT (EArmObjAestInterruptArray,              CmArmAestInterruptParser),
  CM_PARSER_ADD_OBJECT (EArmObjAestMemoryNode,                  CmArmAestMemoryNodeParser),
  CM_PARSER_ADD_OBJECT (EArmObjAestSmmuNode,                    CmArmAestSmmuNodeParser),
  CM_PARSER_ADD_OBJECT (EArmObjAestVendorNode,                  CmArmAestVendorNodeParser),
  CM_PARSER_ADD_OBJECT (EArmObjAestGicNode,                     CmArmAestGicNodeParser),
  CM_PARSER_ADD_OBJECT (EArmObjAestPcieRootComplexNode,         CmArmAestPcieRootComplexNodeParser),
  CM_PARSER_ADD_OBJECT (EArmObjAestProxyNode,                   CmArmAestProxyNodeParser),
  CM_PARSER_ADD_OBJECT_RESERVED (EArmObjMax)
};

/** A parser for EX64ObjFadtSciInterrupt.
*/
STATIC CONST CM_OBJ_PARSER  CmX64ObjFadtSciInterruptParser[] = {
  { "SciInterrupt", 2, "0x%x", NULL }
};

/** A parser for EX64ObjFadtSciCmdInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmX64ObjFadtSciCmdInfoParser[] = {
  { "SciCmd",      4, "0x%x", NULL },
  { "AcpiEnable",  1, "0x%x", NULL },
  { "AcpiDisable", 1, "0x%x", NULL },
  { "S4BiosReq",   1, "0x%x", NULL },
  { "PstateCnt",   1, "0x%x", NULL },
  { "CstCnt",      1, "0x%x", NULL }
};

/** A parser for EX64ObjFadtPmBlockInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmX64ObjFadtPmBlockInfoParser[] = {
  { "Pm1aEvtBlk", 4, "0x%x", NULL },
  { "Pm1bEvtBlk", 4, "0x%x", NULL },
  { "Pm1aCntBlk", 4, "0x%x", NULL },
  { "Pm1bCntBlk", 4, "0x%x", NULL },
  { "Pm2CntBlk",  4, "0x%x", NULL },
  { "PmTmrBlk",   4, "0x%x", NULL },
  { "Pm1EvtLen",  1, "0x%x", NULL },
  { "Pm1CntLen",  1, "0x%x", NULL },
  { "Pm2CntLen",  1, "0x%x", NULL },
  { "PmTmrLen",   1, "0x%x", NULL }
};

/** A parser for EX64ObjFadtGpeBlockInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmX64ObjFadtGpeBlockInfoParser[] = {
  { "Gpe0Blk",    4, "0x%x", NULL },
  { "Gpe1Blk",    4, "0x%x", NULL },
  { "Gpe0BlkLen", 1, "0x%x", NULL },
  { "Gpe1BlkLen", 1, "0x%x", NULL },
  { "Gpe1Base",   1, "0x%x", NULL }
};

/** A parser for EX64ObjFadtXpmBlockInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmX64ObjFadtXpmBlockInfoParser[] = {
  { "XPm1aEvtBlk", sizeof (EFI_ACPI_6_5_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "XPm1bEvtBlk", sizeof (EFI_ACPI_6_5_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "XPm1aCntBlk", sizeof (EFI_ACPI_6_5_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "XPm1bCntBlk", sizeof (EFI_ACPI_6_5_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "XPm2CntBlk",  sizeof (EFI_ACPI_6_5_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "XPmTmrBlk",   sizeof (EFI_ACPI_6_5_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) }
};

/** A parser for EX64ObjFadtXgpeBlockInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmX64ObjFadtXgpeBlockInfoParser[] = {
  { "XGpe0Blk", sizeof (EFI_ACPI_6_5_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "XGpe1Blk", sizeof (EFI_ACPI_6_5_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) }
};

/** A parser for EX64ObjFadtSleepBlockInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmX64ObjFadtSleepBlockInfoParser[] = {
  { "SleepControlReg", sizeof (EFI_ACPI_6_5_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "SleepStatusReg",  sizeof (EFI_ACPI_6_5_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) }
};

/** A parser for EX64ObjFadtResetBlockInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmX64ObjFadtResetBlockInfoParser[] = {
  { "ResetReg",   sizeof (EFI_ACPI_6_5_GENERIC_ADDRESS_STRUCTURE),
    NULL, NULL, AcpiGenericAddressParser,
    ARRAY_SIZE (AcpiGenericAddressParser) },
  { "ResetValue", 1,                                              "0x%x",NULL }
};

/** A parser for EX64ObjFadtMiscInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmX64ObjFadtMiscInfoParser[] = {
  { "PLvl2Lat",    2, "0x%x", NULL },
  { "PLvl3Lat",    2, "0x%x", NULL },
  { "FlushSize",   2, "0x%x", NULL },
  { "FlushStride", 2, "0x%x", NULL },
  { "DutyOffset",  1, "0x%x", NULL },
  { "DutyWidth",   1, "0x%x", NULL },
  { "DayAlrm",     1, "0x%x", NULL },
  { "MonAlrm",     1, "0x%x", NULL },
  { "Century",     1, "0x%x", NULL }
};

/** A parser for EX64ObjWsmtFlagsInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmX64ObjWsmtFlagsInfoParser[] = {
  { "WsmtFlags", 4, "0x%x", NULL }
};

/** A parser for EX64ObjHpetInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmX64ObjHpetInfoParser[] = {
  { "BaseAddressLower32Bit",                     4, "0x%x", NULL },
  { "MainCounterMinimumClockTickInPeriodicMode", 2, "0x%x", NULL },
  { "PageProtectionAndOemAttribute",             1, "0x%x", NULL }
};

/** A parser for EX64ObjMadtInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmX64ObjMadtInfoParser[] = {
  { "LocalApicAddress", 4,                        "0x%x", NULL },
  { "Flags",            4,                        "0x%x", NULL },
  { "ApicMode",         sizeof (LOCAL_APIC_MODE), "0x%x", NULL }
};

/** A parser for CmArchCommonLocalApicX2ApicInfoParser.
*/
STATIC CONST CM_OBJ_PARSER  CmX64ObjLocalApicX2ApicInfoParser[] = {
  { "ApicId",           4,                        "0x%x", NULL },
  { "Flags",            4,                        "0x%x", NULL },
  { "AcpiProcessorUid", 4,                        "0x%x", NULL },
  { "CstToken",         sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "CsdToken",         sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "PctToken",         sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "PssToken",         sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "PpcToken",         sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "PsdToken",         sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "CpcToken",         sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "StaToken",         sizeof (CM_OBJECT_TOKEN), "0x%p", NULL }
};

/** A parser for CmX64IoApicInfoParser.
*/
STATIC CONST CM_OBJ_PARSER  CmX64IoApicInfoParser[] = {
  { "IoApicId",                  1, "0x%x", NULL },
  { "IoApicAddress",             4, "0x%x", NULL },
  { "GlobalSystemInterruptBase", 4, "0x%x", NULL }
};

/** A parser for CmX64IntrSourceOverrideInfoParser.
*/
STATIC CONST CM_OBJ_PARSER  CmX64IntrSourceOverrideInfoParser[] = {
  { "Bus",                   1, "0x%x", NULL },
  { "Source",                1, "0x%x", NULL },
  { "GlobalSystemInterrupt", 4, "0x%x", NULL },
  { "Flags",                 2, "0x%x", NULL }
};

/** A parser for CmX64LocalApicNmiInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmX64LocalApicNmiInfo[] = {
  { "Flags",            2, "0x%x", NULL },
  { "AcpiProcessorUid", 4, "0x%x", NULL },
  { "LocalApicLint",    1, "0x%x", NULL }
};

/** A parser for EX64ObjFacsInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmX64ObjFacsInfoParser[] = {
  { "FirmwareWakingVector",  4, "0x%x",   NULL },
  { "Flags",                 4, "0x%x",   NULL },
  { "XFirmwareWakingVector", 8, "0x%llx", NULL },
  { "OspmFlags",             4, "0x%x",   NULL }
};

/** A parser for CmX64LocalApicX2ApicAffinityInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmX64LocalApicX2ApicAffinityInfo[] = {
  { "ApicMode",             sizeof (LOCAL_APIC_MODE), "0x%x", NULL },
  { "ApicId",               4,                        "0x%x", NULL },
  { "ProximityDomain",      4,                        "0x%x", NULL },
  { "Flags",                4,                        "0x%x", NULL },
  { "ClockDomain",          4,                        "0x%x", NULL },
  { "ProximityDomainToken", sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
  { "ClockDomainToken",     sizeof (CM_OBJECT_TOKEN), "0x%p", NULL },
};

/** A parser for CmX64Ia32MachineCheckBankInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmX64Ia32MachineCheckBankInfoParser[] = {
  { "ClearOnInit",         1, "0x%x",   NULL },
  { "StatusDataFormat",    1, "0x%x",   NULL },
  { "ControlMSRegAddress", 4, "0x%x",   NULL },
  { "ControlInitData",     8, "0x%llx", NULL },
  { "StatusMSRegAddress",  4, "0x%x",   NULL },
  { "AddrMSRegAddress",    4, "0x%x",   NULL },
  { "MiscMSRegAddress",    4, "0x%x",   NULL },
};

/** A parser for MACHINE_CHECK_ERROR_SOURCE_COMMON_INFO
*/
STATIC CONST CM_OBJ_PARSER  CmX64Ia32ErrSourceMachineCheckCommonInfoParser[] = {
  { "Common",                    sizeof (ERROR_SOURCE_COMMON_INFO),
    NULL, NULL, CmArchCommonErrSourceCommonInfoParser,
    ARRAY_SIZE (CmArchCommonErrSourceCommonInfoParser) },
  { "MachineBankInfoTokenArray", sizeof (CM_ARCH_COMMON_OBJ_REF),  "0x%p",NULL },
};

/** A parser for CmX64Ia32ErrSourceMachineCheckExceptionInfo
*/
STATIC CONST CM_OBJ_PARSER  CmX64Ia32ErrSourceMachineCheckExceptionInfoParser[] = {
  { "MachineCheckCommon",    sizeof (MACHINE_CHECK_ERROR_SOURCE_COMMON_INFO),
    NULL, NULL, CmX64Ia32ErrSourceMachineCheckCommonInfoParser,
    ARRAY_SIZE (CmX64Ia32ErrSourceMachineCheckCommonInfoParser), },
  { "GlobalCapInitData",     8,                                              "0x%llx",  NULL },
  { "GlobalControlInitData", 8,                                              "0x%llx",  NULL },
};

/** A parser for EX64ObjErrSourceIa32CorrectedMachineCheckInfo
*/
STATIC CONST CM_OBJ_PARSER  CmX64Ia32ErrSourceCorrectedMachineCheckInfoParser[] = {
  { "MachineCheckCommon", sizeof (MACHINE_CHECK_ERROR_SOURCE_COMMON_INFO),
    NULL, NULL, CmX64Ia32ErrSourceMachineCheckCommonInfoParser,
    ARRAY_SIZE (CmX64Ia32ErrSourceMachineCheckCommonInfoParser), },
  { "NotificationInfo",   sizeof (EFI_ACPI_6_6_HARDWARE_ERROR_NOTIFICATION_STRUCTURE),
    NULL, NULL, AcpiHwErrNotificationParser,
    ARRAY_SIZE (AcpiHwErrNotificationParser) },
};

/** A parser for CmX64Ia32ErrSourceDeferredMachineCheckInfo
*/
STATIC CONST CM_OBJ_PARSER  CmX64Ia32ErrSourceDeferredMachineCheckInfoParser[] = {
  { "MachineCheckCommon", sizeof (MACHINE_CHECK_ERROR_SOURCE_COMMON_INFO),
    NULL, NULL, CmX64Ia32ErrSourceMachineCheckCommonInfoParser,
    ARRAY_SIZE (CmX64Ia32ErrSourceMachineCheckCommonInfoParser), },
  { "NotificationInfo",   sizeof (EFI_ACPI_6_6_HARDWARE_ERROR_NOTIFICATION_STRUCTURE),
    NULL, NULL, AcpiHwErrNotificationParser,
    ARRAY_SIZE (AcpiHwErrNotificationParser) },
};

/** A parser for CmX64Ia32ErrSourceNmiInfo
*/
STATIC CONST CM_OBJ_PARSER  CmX64Ia32ErrSourceNmiInfoParser[] = {
  { "Common",           sizeof (ERROR_SOURCE_COMMON_INFO),
    NULL, NULL, CmArchCommonErrSourceCommonInfoParser,
    ARRAY_SIZE (CmArchCommonErrSourceCommonInfoParser) },
  { "MaxRawDataLength", 4,                                "0x%x",NULL },
};

/** A parser for CmX64ProcessorSpecificBlockInfo
*/
STATIC CONST CM_OBJ_PARSER  CmX64ProcessorSpecificBlockInfoParser[] = {
  { "BlockIdentifier",        sizeof (UINT8),  "0x%x", NULL },
  { "Revision",               sizeof (UINT16), "0x%x", NULL },
  { "UseConditionAttributes", sizeof (UINT32), "0x%x", NULL },
};

/** A parser for X64 namespace objects.
*/
STATIC CONST CM_OBJ_PARSER_ARRAY  X64NamespaceObjectParser[] = {
  CM_PARSER_ADD_OBJECT_RESERVED (EX64ObjReserved),
  CM_PARSER_ADD_OBJECT (EX64ObjFadtSciInterrupt,                      CmX64ObjFadtSciInterruptParser),
  CM_PARSER_ADD_OBJECT (EX64ObjFadtSciCmdInfo,                        CmX64ObjFadtSciCmdInfoParser),
  CM_PARSER_ADD_OBJECT (EX64ObjFadtPmBlockInfo,                       CmX64ObjFadtPmBlockInfoParser),
  CM_PARSER_ADD_OBJECT (EX64ObjFadtGpeBlockInfo,                      CmX64ObjFadtGpeBlockInfoParser),
  CM_PARSER_ADD_OBJECT (EX64ObjFadtXpmBlockInfo,                      CmX64ObjFadtXpmBlockInfoParser),
  CM_PARSER_ADD_OBJECT (EX64ObjFadtXgpeBlockInfo,                     CmX64ObjFadtXgpeBlockInfoParser),
  CM_PARSER_ADD_OBJECT (EX64ObjFadtSleepBlockInfo,                    CmX64ObjFadtSleepBlockInfoParser),
  CM_PARSER_ADD_OBJECT (EX64ObjFadtResetBlockInfo,                    CmX64ObjFadtResetBlockInfoParser),
  CM_PARSER_ADD_OBJECT (EX64ObjFadtMiscInfo,                          CmX64ObjFadtMiscInfoParser),
  CM_PARSER_ADD_OBJECT (EX64ObjWsmtFlagsInfo,                         CmX64ObjWsmtFlagsInfoParser),
  CM_PARSER_ADD_OBJECT (EX64ObjHpetInfo,                              CmX64ObjHpetInfoParser),
  CM_PARSER_ADD_OBJECT (EX64ObjMadtInfo,                              CmX64ObjMadtInfoParser),
  CM_PARSER_ADD_OBJECT (EX64ObjLocalApicX2ApicInfo,                   CmX64ObjLocalApicX2ApicInfoParser),
  CM_PARSER_ADD_OBJECT (EX64ObjIoApicInfo,                            CmX64IoApicInfoParser),
  CM_PARSER_ADD_OBJECT (EX64ObjIntrSourceOverrideInfo,                CmX64IntrSourceOverrideInfoParser),
  CM_PARSER_ADD_OBJECT (EX64ObjLocalApicX2ApicNmiInfo,                CmX64LocalApicNmiInfo),
  CM_PARSER_ADD_OBJECT (EX64ObjFacsInfo,                              CmX64ObjFacsInfoParser),
  CM_PARSER_ADD_OBJECT (EX64ObjLocalApicX2ApicAffinityInfo,           CmX64LocalApicX2ApicAffinityInfo),
  CM_PARSER_ADD_OBJECT (EX64ObjIa32MachineCheckBankInfo,              CmX64Ia32MachineCheckBankInfoParser),
  CM_PARSER_ADD_OBJECT (EX64ObjErrSourceIa32MachineCheckExceptionInfo,CmX64Ia32ErrSourceMachineCheckExceptionInfoParser),
  CM_PARSER_ADD_OBJECT (EX64ObjErrSourceIa32CorrectedMachineCheckInfo,CmX64Ia32ErrSourceCorrectedMachineCheckInfoParser),
  CM_PARSER_ADD_OBJECT (EX64ObjErrSourceIa32DeferredMachineCheckInfo, CmX64Ia32ErrSourceDeferredMachineCheckInfoParser),
  CM_PARSER_ADD_OBJECT (EX64ObjErrSourceIa32NmiInfo,                  CmX64Ia32ErrSourceNmiInfoParser),
  CM_PARSER_ADD_OBJECT (EX64ObjProcessorSpecificBlockInfo,            CmX64ProcessorSpecificBlockInfoParser),
  CM_PARSER_ADD_OBJECT_RESERVED (EX64ObjMax)
};

/** A parser for RISC-V namespace objects.
*/
STATIC CONST CM_OBJ_PARSER_ARRAY  RiscVNamespaceObjectParser[] = {
  CM_PARSER_ADD_OBJECT_RESERVED (ERiscVObjReserved),
  CM_PARSER_ADD_OBJECT (ERiscVObjRintcInfo,                 CmRiscVRintcInfoParser),
  CM_PARSER_ADD_OBJECT (ERiscVObjImsicInfo,                 CmRiscVImsicInfoParser),
  CM_PARSER_ADD_OBJECT (ERiscVObjAplicInfo,                 CmRiscVAplicInfoParser),
  CM_PARSER_ADD_OBJECT (ERiscVObjPlicInfo,                  CmRiscVPlicInfoParser),
  CM_PARSER_ADD_OBJECT (ERiscVObjIsaStringInfo,             CmRiscVIsaStringInfoParser),
  CM_PARSER_ADD_OBJECT (ERiscVObjCmoInfo,                   CmRiscVCmoInfoParser),
  CM_PARSER_ADD_OBJECT (ERiscVObjMmuInfo,                   CmRiscVMmuInfoParser),
  CM_PARSER_ADD_OBJECT (ERiscVObjTimerInfo,                 CmRiscVTimerInfoParser),
  CM_PARSER_ADD_OBJECT (ERiscVObjProcessorSpecificBlockInfo,CmRiscVProcessorSpecificBlockInfoParser),
  CM_PARSER_ADD_OBJECT (ERiscVObjRimtIommuInfo,             CmRiscVRimtIommuInfoParser),
  CM_PARSER_ADD_OBJECT (ERiscVObjRimtInterruptWireInfo,     CmRiscVRimtInterruptWireInfoParser),
  CM_PARSER_ADD_OBJECT (ERiscVObjRimtPcieRcInfo,            CmRiscVRimtPcieRcInfoParser),
  CM_PARSER_ADD_OBJECT (ERiscVObjRimtPlatformDeviceInfo,    CmRiscVRimtPlatformDeviceInfoParser),
  CM_PARSER_ADD_OBJECT (ERiscVObjRimtIdMappingInfo,         CmRiscVRimtIdMappingInfoParser),
  CM_PARSER_ADD_OBJECT_RESERVED (ERiscVObjMax)
};

/** A parser for ELoongArch64ObjMadtInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmLoongArch64MadtInfoParser[] = {
  { "LocalApicAddress", 4, "0x%x", NULL },
  { "Flags",            4, "0x%x", NULL }
};

/** A parser for ELoongArch64ObjCorePicInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmLoongArch64CorePicInfoParser[] = {
  { "Version",          1, "0x%x", NULL },
  { "AcpiProcessorUid", 4, "0x%x", NULL },
  { "CoreId",           4, "0x%x", NULL },
  { "Flags",            4, "0x%x", NULL }
};

/** A parser for ELoongArch64ObjLioPicInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmLoongArch64LioPicInfoParser[] = {
  { "Version",    1,                   "0x%x",   NULL    },
  { "Address",    8,                   "0x%llx", NULL    },
  { "Size",       2,                   "0x%x",   NULL    },
  { "Cascade",    sizeof (UINT8) * 2,  NULL,     HexDump },
  { "CascadeMap", sizeof (UINT32) * 2, NULL,     HexDump }
};

/** A parser for ELoongArch64ObjHtPicInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmLoongArch64HtPicInfoParser[] = {
  { "Version", 1,                  "0x%x",   NULL    },
  { "Address", 8,                  "0x%llx", NULL    },
  { "Size",    2,                  "0x%x",   NULL    },
  { "Cascade", sizeof (UINT8) * 8, NULL,     HexDump }
};

/** A parser for ELoongArch64ObjEioPicInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmLoongArch64EioPicInfoParser[] = {
  { "Version", 1, "0x%x",   NULL },
  { "Cascade", 1, "0x%x",   NULL },
  { "Node",    1, "0x%x",   NULL },
  { "NodeMap", 8, "0x%llx", NULL }
};

/** A parser for ELoongArch64ObjMsiPicInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmLoongArch64MsiPicInfoParser[] = {
  { "Version",    1, "0x%x",   NULL },
  { "MsgAddress", 8, "0x%llx", NULL },
  { "Start",      4, "0x%x",   NULL },
  { "Count",      4, "0x%x",   NULL }
};

/** A parser for ELoongArch64ObjBioPicInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmLoongArch64BioPicInfoParser[] = {
  { "Version", 1, "0x%x",   NULL },
  { "Address", 8, "0x%llx", NULL },
  { "Size",    2, "0x%x",   NULL },
  { "Id",      2, "0x%x",   NULL },
  { "GsiBase", 2, "0x%x",   NULL }
};

/** A parser for ELoongArch64ObjLpcPicInfo.
*/
STATIC CONST CM_OBJ_PARSER  CmLoongArch64LpcPicInfoParser[] = {
  { "Version", 1, "0x%x",   NULL },
  { "Address", 8, "0x%llx", NULL },
  { "Size",    2, "0x%x",   NULL },
  { "Cascade", 1, "0x%x",   NULL }
};

/** A parser for LoongArch64 namespace objects.
*/
STATIC CONST CM_OBJ_PARSER_ARRAY  LoongArch64NamespaceObjectParser[] = {
  CM_PARSER_ADD_OBJECT_RESERVED (ELoongArch64ObjReserved),
  CM_PARSER_ADD_OBJECT (ELoongArch64ObjMadtInfo,          CmLoongArch64MadtInfoParser),
  CM_PARSER_ADD_OBJECT (ELoongArch64ObjCorePicInfo,       CmLoongArch64CorePicInfoParser),
  CM_PARSER_ADD_OBJECT (ELoongArch64ObjLioPicInfo,        CmLoongArch64LioPicInfoParser),
  CM_PARSER_ADD_OBJECT (ELoongArch64ObjHtPicInfo,         CmLoongArch64HtPicInfoParser),
  CM_PARSER_ADD_OBJECT (ELoongArch64ObjEioPicInfo,        CmLoongArch64EioPicInfoParser),
  CM_PARSER_ADD_OBJECT (ELoongArch64ObjMsiPicInfo,        CmLoongArch64MsiPicInfoParser),
  CM_PARSER_ADD_OBJECT (ELoongArch64ObjBioPicInfo,        CmLoongArch64BioPicInfoParser),
  CM_PARSER_ADD_OBJECT (ELoongArch64ObjLpcPicInfo,        CmLoongArch64LpcPicInfoParser),
  CM_PARSER_ADD_OBJECT_RESERVED (ELoongArch64ObjMax)
};

/** A parser for EStdObjCfgMgrInfo.
*/
STATIC CONST CM_OBJ_PARSER  StdObjCfgMgrInfoParser[] = {
  { "Revision", 4, "0x%x", NULL       },
  { "OemId[6]", 6, NULL,   PrintChars }
};

/** A parser for EStdObjAcpiTableList.
*/
STATIC CONST CM_OBJ_PARSER  StdObjAcpiTableInfoParser[] = {
  { "AcpiTableSignature", 4,                                      NULL,   PrintChars },
  { "AcpiTableRevision",  1,                                      "%d",   NULL       },
  { "TableGeneratorId",   sizeof (ACPI_TABLE_GENERATOR_ID),       "0x%x", NULL       },
  { "AcpiTableData",      sizeof (EFI_ACPI_DESCRIPTION_HEADER *), "0x%p", NULL       },
  { "OemTableId",         8,                                      NULL,   PrintChars },
  { "OemRevision",        4,                                      "0x%x", NULL       },
  { "MinorRevision",      1,                                      "0x%x", NULL       },
};

/** A parser for EStdObjSmbiosTableList.
*/
STATIC CONST CM_OBJ_PARSER  StdObjSmbiosTableInfoParser[] = {
  { "TableGeneratorId", sizeof (SMBIOS_TABLE_GENERATOR_ID), "0x%x", NULL },
  { "SmbiosTableData",  sizeof (SMBIOS_STRUCTURE *),        "0x%p", NULL }
};

/** A parser for Standard namespace objects.
*/
STATIC CONST CM_OBJ_PARSER_ARRAY  StdNamespaceObjectParser[] = {
  CM_PARSER_ADD_OBJECT (EStdObjCfgMgrInfo,      StdObjCfgMgrInfoParser),
  CM_PARSER_ADD_OBJECT (EStdObjAcpiTableList,   StdObjAcpiTableInfoParser),
  CM_PARSER_ADD_OBJECT (EStdObjSmbiosTableList, StdObjSmbiosTableInfoParser),
  CM_PARSER_ADD_OBJECT_RESERVED (EStdObjMax)
};

/** Print string data.

  The string must be NULL terminated.

  @param [in]  Format  Format to print the Ptr.
  @param [in]  Ptr     Pointer to the string.
  @param [in]  Length  Length of the field
**/
STATIC
VOID
EFIAPI
PrintString (
  IN CONST CHAR8  *Format,
  IN UINT8        *Ptr,
  IN UINT32       Length
  )
{
  if (Ptr == NULL) {
    ASSERT (0);
    return;
  }

  DEBUG ((DEBUG_INFO, "%a", Ptr));
}

/** Print GUID data.

  @param [in]  Format  Format to print the Ptr.
  @param [in]  Ptr     Pointer to the GUID.
  @param [in]  Length  Length of the field.
**/
STATIC
VOID
EFIAPI
PrintGuid (
  IN CONST CHAR8  *Format,
  IN UINT8        *Ptr,
  IN UINT32       Length
  )
{
  if ((Ptr == NULL) || (Length != sizeof (GUID))) {
    ASSERT (0);
    return;
  }

  DEBUG ((DEBUG_INFO, "%g", (GUID *)Ptr));
}

/** Print string from pointer.

  The string must be NULL terminated.

  @param [in]  Format      Format to print the string.
  @param [in]  Ptr         Pointer to the string pointer.
  @param [in]  Length      Length of the field
**/
STATIC
VOID
EFIAPI
PrintStringPtr (
  IN CONST CHAR8  *Format,
  IN UINT8        *Ptr,
  IN UINT32       Length
  )
{
  UINT8  *String;

  if (Ptr == NULL) {
    ASSERT (0);
    return;
  }

  String = *(UINT8 **)Ptr;

  if (String == NULL) {
    String = (UINT8 *)"(NULLPTR)";
  }

  PrintString (Format, String, Length);
}

/** Print characters.

  @param [in]  Format  Format to print the Ptr.
  @param [in]  Ptr     Pointer to the characters.
  @param [in]  Length  Length of the field
**/
STATIC
VOID
EFIAPI
PrintChars (
  IN  CONST CHAR8  *Format,
  IN  UINT8        *Ptr,
  IN  UINT32       Length
  )
{
  UINT32  Index;

  for (Index = 0; Index < Length; Index++) {
    DEBUG ((DEBUG_INFO, "%c", Ptr[Index]));
  }
}

/** Dump data in Hex format

  @param [in]  Format  Format to print the Ptr.
  @param [in]  Ptr     Pointer to the string.
  @param [in]  Length  Length of the field
**/
STATIC
VOID
EFIAPI
HexDump (
  IN CONST CHAR8  *Format,
  IN UINT8        *Ptr,
  IN UINT32       Length
  )
{
  DUMP_HEX (DEBUG_INFO, 0, Ptr, Length, "");
}

/** Print fields of the objects.

  @param [in]  Data           Pointer to the object to print.
  @param [in]  Parser         Parser containing the object fields.
  @param [in]  ItemCount      Number of entries/fields in the Parser.
  @param [in]  RemainingSize  Parse at most *RemainingSize bytes.
                              This function decrements the value
                              from the number bytes consumed.
  @param [in]  IndentLevel    Indentation to use when printing.
**/
STATIC
VOID
PrintCmObjDesc (
  IN        VOID           *Data,
  IN  CONST CM_OBJ_PARSER  *Parser,
  IN        UINTN          ItemCount,
  IN        INTN           *RemainingSize,
  IN        UINT32         IndentLevel
  )
{
  UINT32  Index;
  UINT32  IndentIndex;
  INTN    SubStructSize;

  if ((Data == NULL)    ||
      (Parser == NULL)  ||
      (ItemCount == 0)  ||
      (RemainingSize == NULL))
  {
    ASSERT (0);
    return;
  }

  // Print each field.
  for (Index = 0; Index < ItemCount; Index++) {
    // Check there is enough space in left.
    *RemainingSize -= Parser[Index].Length;
    if (*RemainingSize < 0) {
      DEBUG ((
        DEBUG_ERROR,
        "\nERROR: %a: Buffer overrun\n",
        Parser[Index].NameStr
        ));
      ASSERT (0);
      return;
    }

    // Indentation
    for (IndentIndex = 0; IndentIndex < IndentLevel; IndentIndex++) {
      DEBUG ((DEBUG_INFO, "  "));
    }

    DEBUG ((
      DEBUG_INFO,
      "%-*a :",
      OUTPUT_FIELD_COLUMN_WIDTH - 2 * IndentLevel,
      Parser[Index].NameStr
      ));
    if (Parser[Index].PrintFormatter != NULL) {
      Parser[Index].PrintFormatter (Parser[Index].Format, Data, Parser[Index].Length);
    } else if (Parser[Index].Format != NULL) {
      switch (Parser[Index].Length) {
        case 1:
          DEBUG ((DEBUG_INFO, Parser[Index].Format, *(UINT8 *)Data));
          break;
        case 2:
          DEBUG ((DEBUG_INFO, Parser[Index].Format, *(UINT16 *)Data));
          break;
        case 4:
          DEBUG ((DEBUG_INFO, Parser[Index].Format, *(UINT32 *)Data));
          break;
        case 8:
          DEBUG ((DEBUG_INFO, Parser[Index].Format, ReadUnaligned64 (Data)));
          break;
        default:
          DEBUG ((
            DEBUG_INFO,
            "\nERROR: %a: CANNOT PARSE THIS FIELD, Field Length = %d\n",
            Parser[Index].NameStr,
            Parser[Index].Length
            ));
      } // switch
    } else if (Parser[Index].SubObjParser != NULL) {
      SubStructSize = Parser[Index].Length;

      DEBUG ((DEBUG_INFO, "\n"));
      PrintCmObjDesc (
        Data,
        Parser[Index].SubObjParser,
        Parser[Index].SubObjItemCount,
        &SubStructSize,
        IndentLevel + 1
        );
    } else {
      ASSERT (0);
      DEBUG ((
        DEBUG_INFO,
        "\nERROR: %a: CANNOT PARSE THIS FIELD, Field Length = %d\n",
        Parser[Index].NameStr,
        Parser[Index].Length
        ));
    }

    DEBUG ((DEBUG_INFO, "\n"));
    Data = (UINT8 *)Data + Parser[Index].Length;
  } // for
}

/** Parse and print a CmObjDesc.

  @param [in]  CmObjDesc  The CmObjDesc to parse and print.
**/
VOID
EFIAPI
ParseCmObjDesc (
  IN  CONST CM_OBJ_DESCRIPTOR  *CmObjDesc
  )
{
  UINTN                       ObjId;
  UINTN                       NameSpaceId;
  UINT32                      ObjIndex;
  UINT32                      ObjectCount;
  INTN                        RemainingSize;
  INTN                        Offset;
  CONST  CM_OBJ_PARSER_ARRAY  *ParserArray;

  if ((CmObjDesc == NULL) || (CmObjDesc->Data == NULL)) {
    return;
  }

  NameSpaceId = GET_CM_NAMESPACE_ID (CmObjDesc->ObjectId);
  ObjId       = GET_CM_OBJECT_ID (CmObjDesc->ObjectId);

  switch (NameSpaceId) {
    case EObjNameSpaceStandard:
      if (ObjId >= EStdObjMax) {
        ASSERT (0);
        return;
      }

      if (ObjId >= ARRAY_SIZE (StdNamespaceObjectParser)) {
        DEBUG ((DEBUG_ERROR, "ObjId 0x%x is missing from the StdNamespaceObjectParser array\n", ObjId));
        ASSERT (0);
        return;
      }

      ParserArray = &StdNamespaceObjectParser[ObjId];
      break;
    case EObjNameSpaceArm:
      if (ObjId >= EArmObjMax) {
        ASSERT (0);
        return;
      }

      if (ObjId >= ARRAY_SIZE (ArmNamespaceObjectParser)) {
        DEBUG ((DEBUG_ERROR, "ObjId 0x%x is missing from the ArmNamespaceObjectParser array\n", ObjId));
        ASSERT (0);
        return;
      }

      ParserArray = &ArmNamespaceObjectParser[ObjId];
      break;

    case EObjNameSpaceRiscV:
      if (ObjId >= ERiscVObjMax) {
        ASSERT (0);
        return;
      }

      if (ObjId >= ARRAY_SIZE (RiscVNamespaceObjectParser)) {
        DEBUG ((DEBUG_ERROR, "ObjId 0x%x is missing from the RiscVNamespaceObjectParser array\n", ObjId));
        ASSERT (0);
        return;
      }

      ParserArray = &RiscVNamespaceObjectParser[ObjId];
      break;

    case EObjNameSpaceLoongArch64:
      if (ObjId >= ELoongArch64ObjMax) {
        ASSERT (0);
        return;
      }

      if (ObjId >= ARRAY_SIZE (LoongArch64NamespaceObjectParser)) {
        DEBUG ((DEBUG_ERROR, "ObjId 0x%x is missing from the LoongArch64NamespaceObjectParser array\n", ObjId));
        ASSERT (0);
        return;
      }

      ParserArray = &LoongArch64NamespaceObjectParser[ObjId];
      break;

    case EObjNameSpaceArchCommon:
      if (ObjId >= EArchCommonObjMax) {
        ASSERT (0);
        return;
      }

      if (ObjId >= ARRAY_SIZE (ArchCommonNamespaceObjectParser)) {
        DEBUG ((DEBUG_ERROR, "ObjId 0x%x is missing from the ArchCommonNamespaceObjectParser array\n", ObjId));
        ASSERT (0);
        return;
      }

      ParserArray = &ArchCommonNamespaceObjectParser[ObjId];
      break;

    case EObjNameSpaceX64:
      if (ObjId >= EX64ObjMax) {
        ASSERT (0);
        return;
      }

      if (ObjId >= ARRAY_SIZE (X64NamespaceObjectParser)) {
        DEBUG ((DEBUG_ERROR, "ObjId 0x%x is missing from the X64NamespaceObjectParser array\n", ObjId));
        ASSERT (0);
        return;
      }

      ParserArray = &X64NamespaceObjectParser[ObjId];
      break;

    default:
      // Not supported
      DEBUG ((DEBUG_ERROR, "NameSpaceId 0x%x, ObjId 0x%x is not supported by the parser\n", NameSpaceId, ObjId));
      ASSERT (0);
      return;
  } // switch

  ObjectCount   = CmObjDesc->Count;
  RemainingSize = CmObjDesc->Size;
  Offset        = 0;

  for (ObjIndex = 0; ObjIndex < ObjectCount; ObjIndex++) {
    DEBUG ((
      DEBUG_INFO,
      "\n%-*a [%d/%d]:\n",
      OUTPUT_FIELD_COLUMN_WIDTH,
      ParserArray->ObjectName,
      ObjIndex + 1,
      ObjectCount
      ));

    ASSERT (ObjId == ParserArray->ObjectId);

    if (ParserArray->Parser == NULL) {
      DEBUG ((DEBUG_ERROR, "Parser not implemented\n"));
      RemainingSize = 0;
    } else {
      PrintCmObjDesc (
        (VOID *)((UINTN)CmObjDesc->Data + Offset),
        ParserArray->Parser,
        ParserArray->ItemCount,
        &RemainingSize,
        1
        );
      if ((RemainingSize > (INTN)CmObjDesc->Size) ||
          (RemainingSize < 0))
      {
        ASSERT (0);
        return;
      }

      Offset = CmObjDesc->Size - RemainingSize;
    }
  } // for

  ASSERT (RemainingSize == 0);
}
