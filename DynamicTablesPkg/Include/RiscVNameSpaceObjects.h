/** @file

  Copyright (c) 2024, Ventana Micro Systems Inc. All rights reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Glossary:
    - Cm or CM   - Configuration Manager
    - Obj or OBJ - Object
    - Std or STD - Standard
**/

#pragma once

#include <AcpiObjects.h>
#include <StandardNameSpaceObjects.h>

#define MAX_ISA_STRING_LENGTH  1024
#define RISCV_HWID_LENGTH      8

#pragma pack(1)

/** The ERISCV_OBJECT_ID enum describes the Object IDs
    in the RISCV Namespace

  Note: Whenever an entry in this enum is updated,
        the following data structures must also be
        updated:
        - CM_OBJECT_TOKEN_FIXER TokenFixer[] in
          Library\Common\DynamicPlatRepoLib\CmObjectTokenFixer.c
*/
typedef enum RiscVObjectID {
  ERiscVObjReserved,                                             ///< 0 - Reserved
  ERiscVObjRintcInfo,                                            ///< 1 - RISC-V RINTC Info
  ERiscVObjImsicInfo,                                            ///< 2 - RISC-V IMSIC Info
  ERiscVObjAplicInfo,                                            ///< 3 - RISC-V APLIC Frame Info
  ERiscVObjPlicInfo,                                             ///< 4 - RISC-V PLIC Info
  ERiscVObjIsaStringInfo,                                        ///< 5 - RISC-V ISA String Info
  ERiscVObjCmoInfo,                                              ///< 6 - RISC-V CMO Info
  ERiscVObjMmuInfo,                                              ///< 7 - RISC-V MMU Type Info
  ERiscVObjTimerInfo,                                            ///< 8 - RISC-V Timer Type Info
  ERiscVObjProcessorSpecificBlockInfo,                           ///< 9 - RISC-V Processor Specific Block Info
  ERiscVObjRimtIommuInfo,                                        ///< 10 - RISC-V RIMT IOMMU Node Info
  ERiscVObjRimtInterruptWireInfo,                                ///< 11 - RISC-V RIMT Interrupt Wire Info
  ERiscVObjRimtPcieRcInfo,                                       ///< 12 - RISC-V RIMT PCIe Root Complex Node Info
  ERiscVObjRimtPlatformDeviceInfo,                               ///< 13 - RISC-V RIMT Platform Device Node Info
  ERiscVObjRimtIdMappingInfo,                                    ///< 14 - RISC-V RIMT ID Mapping Info
  ERiscVObjMax
} ERISCV_OBJECT_ID;

/** A structure that describes the
    RINTC for the Platform.

    ID: ERiscVObjRintcInfo
*/
typedef struct CmRiscVRintcInfo {
  /// Version
  UINT8              Version;

  /** The flags field as described by the RINTC structure
      in the ACPI Specification.
  */
  UINT32             Flags;

  /// Hart ID
  UINT64             HartId;

  /** The ACPI Processor UID. This must match the
      _UID of the CPU Device object information described
      in the DSDT/SSDT for the CPU.
  */
  UINT32             AcpiProcessorUid;

  /// External Interrupt Controller ID
  UINT32             ExtIntcId;

  /// IMSIC Base address
  UINT64             ImsicBaseAddress;

  /// IMSIC Size
  UINT32             ImsicSize;

  /** The proximity domain to which the logical processor belongs.
      This field is used to populate the RINTC affinity structure
      in the SRAT table.
  */
  UINT32             ProximityDomain;

  /** The clock domain to which the logical processor belongs.
      This field is used to populate the RINTC affinity structure
      in the SRAT table.
  */
  UINT32             ClockDomain;

  /** The RINTC Affinity flags field as described by the RINTC Affinity structure
      in the SRAT table.
  */
  UINT32             AffinityFlags;

  /// Reference Token for the CMO info of this processor.
  CM_OBJECT_TOKEN    CmoInfoToken;

  /// Reference Token for the ISA String info of this processor.
  CM_OBJECT_TOKEN    IsaStringInfoToken;

  /// Reference Token for the MMU info of this processor.
  CM_OBJECT_TOKEN    MmuInfoToken;

  /// Reference Token for the CPC info of this processor.
  CM_OBJECT_TOKEN    CpcToken;

  /** Optional field: Reference Token to the ProximityDomain this object
      belongs to. If set to CM_NULL_TOKEN, the following field is used:
        CM_RISCV_RINTC_INFO.ProximityDomain
  */
  CM_OBJECT_TOKEN    ProximityDomainToken;

  /** Optional field: Reference Token to the ClockDomain this object belongs to.
      If set to CM_NULL_TOKEN, the following field is used:
        CM_RISCV_RINTC_INFO.ClockDomain
  */
  CM_OBJECT_TOKEN    ClockDomainToken;
} CM_RISCV_RINTC_INFO;

/** A structure that describes the
    IMSIC information for the Platform.

    ID: ERiscVObjImsicInfo
*/
typedef struct CmRiscVImsicInfo {
  /// Version
  UINT8     Version;

  /** The flags field as described by the IMSIC structure
      in the ACPI Specification.
  */
  UINT32    Flags;

  /// Number of S-mode Interrupt Identities
  UINT16    NumIds;

  /// Number of guest mode Interrupt Identities
  UINT16    NumGuestIds;

  /// Guest Index Bits
  UINT8     GuestIndexBits;

  /// Hart Index Bits
  UINT8     HartIndexBits;

  /// Group Index Bits
  UINT8     GroupIndexBits;

  /// Group Index Shift
  UINT8     GroupIndexShift;
} CM_RISCV_IMSIC_INFO;

typedef struct CmRiscVPlicAplicCommonInfo {
  /// Version
  UINT8     Version;

  /// PLIC/APLIC ID
  UINT8     Id;

  /// Number of Interrupt Sources
  UINT16    NumSources;

  /** The flags field as described by the PLIC/APLIC structure
      in the ACPI Specification.
  */
  UINT32    Flags;

  /// Hardware ID
  UINT64    Hid;

  /// Base address
  UINT64    BaseAddress;

  /// Size
  UINT32    Size;

  /// GSI Base
  UINT32    GsiBase;
} PLIC_APLIC_COMMON_INFO;

/** A structure that describes the
    APLIC information for the Platform.

    ID: ERiscVObjAplicInfo
*/
typedef struct CmRiscVAplicInfo {
  PLIC_APLIC_COMMON_INFO    PlicAplicCommonInfo;

  /// Number of IDCs
  UINT16                    NumIdcs;
} CM_RISCV_APLIC_INFO;

/** A structure that describes the
    PLIC information for the Platform.

    ID: ERiscVObjPlicInfo
*/
typedef struct CmRiscVPlicInfo {
  PLIC_APLIC_COMMON_INFO    PlicAplicCommonInfo;

  /// Max Priority
  UINT16                    MaxPriority;
} CM_RISCV_PLIC_INFO;

/** A structure that describes the
    ISA string for the Platform.

    ID: ERiscVObjIsaStringInfo
*/
typedef struct CmRiscVIsaStringInfo {
  /// Reference Token
  CM_OBJECT_TOKEN    Token;

  /// ISA Length
  UINT16             Length;

  /// ISA String
  CHAR8              IsaString[MAX_ISA_STRING_LENGTH];
} CM_RISCV_ISA_STRING_NODE;

/** A structure that describes the
    CMO of the CPU.

    ID: ERiscVObjCmoInfo
*/
typedef struct CmRiscVCmoInfo {
  /// Reference Token
  CM_OBJECT_TOKEN    Token;

  /// Cbom Block Size
  UINT8              CbomBlockSize;

  /// Cbop Block Size
  UINT8              CbopBlockSize;

  /// Cboz Block Size
  UINT8              CbozBlockSize;
} CM_RISCV_CMO_NODE;

/** A structure that describes the
    MMU of the CPU.

    ID: ERiscVObjMmuInfo
*/
typedef struct CmRiscVMmuInfo {
  /// Reference Token
  CM_OBJECT_TOKEN    Token;

  /// MMU Type
  UINT8              MmuType;
} CM_RISCV_MMU_NODE;

/** A structure that describes the
    Timer for the Platform.

    ID: ERiscVObjTimerInfo
*/
typedef struct CmRiscVTimerInfo {
  /// Flags
  UINT32    Flags;

  /// Time Base Frequency
  UINT64    TimeBaseFrequency;
} CM_RISCV_TIMER_INFO;

/** A structure that describes the
    Processor Specific Block for Smbios type 44 record.

    ID: ERiscVObjProcessorSpecificBlockInfo
*/
typedef struct CmRiscVProcessorSpecificBlockInfo {
  /// Revision
  UINT16    Revision;

  /// The ID of this RISC-V hart.
  UINT64    HartId;

  /// Vendor ID.
  UINT64    VendorId;

  /// Machine Architecture ID.
  UINT64    ArchId;

  /// Machine Implementation ID.
  UINT64    ImplId;
} CM_RISCV_PROCESSOR_SPECIFIC_BLOCK_INFO;

/** A structure that describes a RISC-V IOMMU for the RIMT.

    RISC-V IO Mapping Table (RIMT) Specification v1.0, Table 3.

    ID: ERiscVObjRimtIommuInfo
*/
typedef struct CmRiscVRimtIommuInfo {
  /// Reference Token: the ID mappings that route to this IOMMU refer to it.
  CM_OBJECT_TOKEN    Token;

  /** Hardware ID: the ACPI _HID of a platform IOMMU, or the PCIe Vendor ID +
      Device ID of a PCIe IOMMU, as 8 characters in _HID format (not NULL
      terminated).
  */
  CHAR8              HardwareId[RISCV_HWID_LENGTH];

  /// Base address of the registers; valid for a platform IOMMU only.
  UINT64             BaseAddress;

  /** Flags. Bit 0: the IOMMU is a PCIe device. Bit 1: ProximityDomain is
      valid. Bits [31:2] must be zero.
  */
  UINT32             Flags;

  /// Proximity Domain, valid when Flags bit 1 is set.
  UINT32             ProximityDomain;

  /// PCIe segment of a PCIe IOMMU.
  UINT16             PcieSegmentNumber;

  /// PCIe Bus/Device/Function of a PCIe IOMMU.
  UINT16             PcieBdf;

  /// Number of interrupt wires; 0 if the IOMMU signals MSIs only.
  UINT32             InterruptWireCount;

  /** Reference Token to an array of CM_RISCV_RIMT_INTERRUPT_WIRE_INFO
      (InterruptWireCount entries); CM_NULL_TOKEN when the count is 0.
  */
  CM_OBJECT_TOKEN    InterruptWireToken;
} CM_RISCV_RIMT_IOMMU_INFO;

/** A structure that describes one wired IOMMU interrupt for the RIMT.

    RISC-V IO Mapping Table (RIMT) Specification v1.0, Table 4.

    ID: ERiscVObjRimtInterruptWireInfo
*/
typedef struct CmRiscVRimtInterruptWireInfo {
  /// Global System Interrupt number.
  UINT32    InterruptNumber;

  /** Flags. Bit 0: 1 = level triggered, 0 = edge triggered. Bit 1: 1 = active
      high, 0 = active low. Bits [31:2] must be zero.
  */
  UINT32    Flags;
} CM_RISCV_RIMT_INTERRUPT_WIRE_INFO;

/** A structure that describes a PCIe root complex for the RIMT.

    RISC-V IO Mapping Table (RIMT) Specification v1.0, Table 5.

    ID: ERiscVObjRimtPcieRcInfo
*/
typedef struct CmRiscVRimtPcieRcInfo {
  /// Reference Token for this node.
  CM_OBJECT_TOKEN    Token;

  /// Flags. Bit 0: ATS supported. Bit 1: PRI supported. Bits [31:2] zero.
  UINT32             Flags;

  /// PCIe segment number, as in MCFG and _SEG.
  UINT16             PcieSegmentNumber;

  /// Number of ID mappings.
  UINT32             IdMappingCount;

  /** Reference Token to an array of CM_RISCV_RIMT_ID_MAPPING_INFO
      (IdMappingCount entries).
  */
  CM_OBJECT_TOKEN    IdMappingToken;
} CM_RISCV_RIMT_PCIE_RC_INFO;

/** A structure that describes a platform device behind an IOMMU for the RIMT.

    RISC-V IO Mapping Table (RIMT) Specification v1.0, Table 7.

    ID: ERiscVObjRimtPlatformDeviceInfo
*/
typedef struct CmRiscVRimtPlatformDeviceInfo {
  /// Reference Token for this node.
  CM_OBJECT_TOKEN    Token;

  /// Full path of the device object in the ACPI namespace, NULL terminated.
  CHAR8              *DeviceObjectName;

  /// Number of ID mappings.
  UINT32             IdMappingCount;

  /** Reference Token to an array of CM_RISCV_RIMT_ID_MAPPING_INFO
      (IdMappingCount entries).
  */
  CM_OBJECT_TOKEN    IdMappingToken;
} CM_RISCV_RIMT_PLATFORM_DEVICE_INFO;

/** A structure that describes one ID mapping for the RIMT.

    RISC-V IO Mapping Table (RIMT) Specification v1.0, Table 6.

    ID: ERiscVObjRimtIdMappingInfo
*/
typedef struct CmRiscVRimtIdMappingInfo {
  /// Base of the source ID range.
  UINT32             SourceIdBase;

  /// Number of IDs in the range (a count, not a count minus one).
  UINT32             NumIds;

  /// Base of the destination device_id range at the IOMMU input.
  UINT32             DestinationDeviceIdBase;

  /// Reference Token of the CM_RISCV_RIMT_IOMMU_INFO these IDs go to.
  CM_OBJECT_TOKEN    IommuToken;

  /// Flags. Bit 0: ATS required. Bit 1: PRI required. Bits [31:2] zero.
  UINT32             Flags;
} CM_RISCV_RIMT_ID_MAPPING_INFO;

#pragma pack()
