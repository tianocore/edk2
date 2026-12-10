/** @file
  Arm Error Source Table (AEST) generator header.

  Copyright (c) 2026, Arm Limited. All rights reserved.
  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Reference(s):
  - ACPI for the Armv8-A RAS Extension and RAS System Architecture,
    DEN0085 2.0 EAC2.
    (https://support.arm.com/documentation/den0085/0202/?lang=en)
**/

#pragma once

#include <IndustryStandard/ArmErrorSourceTable.h>

#include <ArmNameSpaceObjects.h>
#include <Protocol/ConfigurationManagerProtocol.h>
#include <TableGenerator.h>

#define AEST_IMPLEMENTED_BITMAP_INDEX   0
#define AEST_GROUP_STATUS_BITMAP_INDEX  1
#define AEST_ADDRESS_MODE_BITMAP_INDEX  2
#define AEST_INTERFACE_BITMAP_COUNT     3

/** Number of bits in an AEST bitmap word.
*/
#define AEST_BITMAP_WORD_BIT_COUNT  64

/** The AEST Table Generator revision.
*/
#define AEST_GENERATOR_REVISION  CREATE_REVISION (1, 0)

/** Information resolved and validated for one AEST node interface.
*/
typedef struct {
  /// Pointer to the node interface CM object.
  CONST CM_ARM_AEST_INTERFACE      *Source;

  /// Implemented, group-status, and address-mode bitmap array pointers.
  CONST CM_ARM_AEST_BITMAP_WORD    *Bitmaps[AEST_INTERFACE_BITMAP_COUNT];

  /// Processor or processor container UID used for interface affinity.
  UINT32                           ProcessorAffinity;

  /// Number of 64-bit words in each bitmap array.
  UINT8                            BitmapWordCount;
} AEST_INTERFACE_INFO;

/** Resolved resource data for a processor node.
*/
typedef union {
  /// PPTT cache identifier for a cache resource.
  UINT32    CacheId;

  /// Level of the TLB described by a TLB resource.
  UINT32    TlbLevel;

  /// Data for a generic processor resource.
  UINT32    GenericData;
} AEST_PROCESSOR_RESOURCE_INFO;

/** Information resolved and validated for a processor node's data.
*/
typedef struct {
  /// Processor or container UID; zero for Global or Shared nodes.
  UINT32                          AcpiProcessorId;

  /// Processor resource type selecting the Resource union member.
  UINT8                           ResourceType;

  /// Global and Shared flags for the processor error node.
  UINT8                           Flags;

  /// Resource data selected by ResourceType.
  AEST_PROCESSOR_RESOURCE_INFO    Resource;
} AEST_PROCESSOR_DATA_INFO;

/** Resolved data for one of the seven AEST node types.
*/
typedef union {
  /// Resolved processor error node data.
  AEST_PROCESSOR_DATA_INFO         Processor;

  /// Resolved memory controller error node data.
  EFI_ACPI_AEST_2_0_MEMORY_DATA    Memory;

  /// Resolved SMMU error node data.
  EFI_ACPI_AEST_2_0_SMMU_DATA      Smmu;

  /// Resolved vendor-defined error node data.
  EFI_ACPI_AEST_2_0_VENDOR_DATA    Vendor;

  /// Resolved GIC error node data.
  EFI_ACPI_AEST_2_0_GIC_DATA       Gic;

  /// Resolved PCIe Root Complex error node data.
  EFI_ACPI_AEST_2_0_PCIE_DATA      Pcie;

  /// Resolved proxy error node data.
  EFI_ACPI_AEST_2_0_PROXY_DATA     Proxy;
} AEST_NODE_DATA_INFO;

/** Information resolved and validated for one AEST node.
*/
typedef struct {
  /// AEST node type selecting the Data union member.
  UINT8                          Type;

  /// Total serialized node length in bytes.
  UINT16                         Length;

  /// Pointer to the common CM data for this node.
  CONST CM_ARM_AEST_COMMON       *Source;

  /// Node-specific data selected by Type.
  AEST_NODE_DATA_INFO            Data;

  /// Resolved interface data and bitmap arrays for this node.
  AEST_INTERFACE_INFO            Interface;

  /// Number of entries returned by CM for the interrupt array.
  UINT32                         InterruptCount;

  /// Pointer to the validated CM interrupt array.
  /// NULL when the node has no interrupts.
  CONST CM_ARM_AEST_INTERRUPT    *Interrupts;
} AEST_NODE_INFO;

/** A typed AEST node group and its Configuration Manager list.
*/
typedef struct {
  /// AEST node type represented by this group.
  UINT8         NodeType;

  /// Size of one CM node object in bytes.
  UINTN         ObjectSize;

  /// Pointer to the CM node object array.
  CONST VOID    *List;

  /// Number of CM node objects in List.
  UINT32        Count;
} AEST_NODE_GROUP;
