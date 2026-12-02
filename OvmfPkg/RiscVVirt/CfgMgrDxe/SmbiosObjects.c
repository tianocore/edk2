/** @file
  SMBIOS Configuration Manager objects for the RISC-V virt platform with
  dynamically generated tables.

  The SMBIOS structures are built by DynamicTablesPkg's SMBIOS generators
  from the objects below: Types 0, 1, 3, 4, 16, 17, 19, 32 (the structures
  the SMBIOS specification requires, DSP0134 3.8.0 section 6.2 Table 4) and
  one Type 44 per hart (RISC-V BRS SMBIOS_100). Type 7 is not built: Table 4
  requires it only for caches external to the processor, and the Device Tree
  describes none.

  What the Device Tree carries is taken from it (the memory ranges, the
  harts, the timebase); the rest is platform policy written here. The same
  values result on every machine that hands this firmware the same Device
  Tree, so QEMU virt and any other machine with that Device Tree serve the
  same tables except where the harts' own identification registers differ.

  Copyright (c) Microsoft Corporation.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <IndustryStandard/Acpi.h>
#include <IndustryStandard/SmBios.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/BaseRiscVSbiLib.h>
#include <Library/DebugLib.h>
#include <Library/DynamicPlatRepoLib.h>
#include <Library/FdtLib.h>
#include <Library/HwInfoParserLib.h>
#include <Library/PcdLib.h>
#include <Library/PrintLib.h>
#include <Protocol/ConfigurationManagerProtocol.h>

#include "ConfigurationManager.h"

///
/// At most this many harts and memory ranges are described.
///
#define SMBIOS_MAX_HARTS          64
#define SMBIOS_MAX_MEMORY_RANGES  8

///
/// A token for a CM object owned by this file: its address. Repository and
/// parser tokens are odd (CM_ABSTRACT_TOKEN_MAKE sets bit 0); these are
/// pointer-aligned, so the two sets never meet.
///
#define SMBIOS_OBJ_TOKEN(Obj)  ((CM_OBJECT_TOKEN)(UINTN)&(Obj))

STATIC CM_STD_OBJ_SMBIOS_TABLE_INFO  mSmbiosTableList[] = {
  { SMBIOS_TYPE_BIOS_INFORMATION,                 CREATE_STD_SMBIOS_TABLE_GEN_ID (EStdSmbiosTableIdType00), NULL },
  { SMBIOS_TYPE_SYSTEM_INFORMATION,               CREATE_STD_SMBIOS_TABLE_GEN_ID (EStdSmbiosTableIdType01), NULL },
  { SMBIOS_TYPE_SYSTEM_ENCLOSURE,                 CREATE_STD_SMBIOS_TABLE_GEN_ID (EStdSmbiosTableIdType03), NULL },
  { SMBIOS_TYPE_PROCESSOR_INFORMATION,            CREATE_STD_SMBIOS_TABLE_GEN_ID (EStdSmbiosTableIdType04), NULL },
  { SMBIOS_TYPE_PHYSICAL_MEMORY_ARRAY,            CREATE_STD_SMBIOS_TABLE_GEN_ID (EStdSmbiosTableIdType16), NULL },
  { SMBIOS_TYPE_MEMORY_DEVICE,                    CREATE_STD_SMBIOS_TABLE_GEN_ID (EStdSmbiosTableIdType17), NULL },
  { SMBIOS_TYPE_MEMORY_ARRAY_MAPPED_ADDRESS,      CREATE_STD_SMBIOS_TABLE_GEN_ID (EStdSmbiosTableIdType19), NULL },
  { SMBIOS_TYPE_SYSTEM_BOOT_INFORMATION,          CREATE_STD_SMBIOS_TABLE_GEN_ID (EStdSmbiosTableIdType32), NULL },
  { SMBIOS_TYPE_PROCESSOR_ADDITIONAL_INFORMATION, CREATE_STD_SMBIOS_TABLE_GEN_ID (EStdSmbiosTableIdType44), NULL },
};

STATIC CM_ARCH_COMMON_PLATFORM_FW_INFO               mFwInfo;
STATIC CM_ARCH_COMMON_SYSTEM_INFO                    mSystemInfo;
STATIC CM_ARCH_COMMON_SYSTEM_ENCLOSURE_INFO          mEnclosureInfo;
STATIC CM_ARCH_COMMON_SYSTEM_BOOT_INFO               mBootInfo;
STATIC CM_ARCH_COMMON_PHYSICAL_MEMORY_ARRAY          mMemoryArray;
STATIC CM_ARCH_COMMON_MEMORY_DEVICE_INFO             mMemoryDevice[SMBIOS_MAX_MEMORY_RANGES];
STATIC CM_ARCH_COMMON_MEMORY_ARRAY_MAPPED_ADDRESS    mMappedAddress[SMBIOS_MAX_MEMORY_RANGES];
STATIC UINT32                                        mMemoryRangeCount;
STATIC CM_ARCH_COMMON_PROCESSOR_SPECIFIC_BLOCK_INFO  mProcBlock[SMBIOS_MAX_HARTS];
STATIC CM_RISCV_PROCESSOR_SPECIFIC_BLOCK_INFO        mRiscVBlock[SMBIOS_MAX_HARTS];
STATIC UINT32                                        mHartCount;
STATIC BOOLEAN                                       mReady;

///
/// The physical-package node of the processor hierarchy (the Type 4 socket),
/// recorded as the FDT parser adds it.
///
STATIC CM_OBJECT_TOKEN  mPackageToken = CM_NULL_TOKEN;

///
/// A copy of that node with the SMBIOS fields filled in, handed to the
/// repository instead of the parser's.
///
STATIC CM_ARCH_COMMON_PROC_HIERARCHY_INFO  mPackageNode;

///
/// The system UUID (SMBIOS Type 1). KEY: fixed, so that the same firmware
/// on two machines with the same Device Tree serves the same tables; it is
/// neither all zeros nor all ones (DSP0134 ANNEX A 4.2.5).
///
STATIC CONST GUID  mSystemUuid = {
  0x5c0ca482, 0x1c34, 0x4a6f, { 0xb7, 0x4d, 0x07, 0xe8, 0x6c, 0x33, 0x1c, 0x30 }
};

/** Read one machine information register of the calling hart through the
    SBI base extension (SBI v3.0, chapter 4).

  @param [in]  FuncId  SBI_EXT_BASE_GET_MVENDORID, _MARCHID or _MIMPID.

  @return The register value, 0 if the call fails.
**/
STATIC
UINT64
SbiBaseValue (
  IN  UINTN  FuncId
  )
{
  SBI_RET  Ret;

  Ret = SbiCall (SBI_EXT_BASE, FuncId, 0);
  return (Ret.Error == SBI_SUCCESS) ? Ret.Value : 0;
}

/** Read a big-endian cell value of 1 or 2 cells.
**/
STATIC
UINT64
ReadCells (
  IN  CONST UINT32  *Cells,
  IN  UINT32        Count
  )
{
  UINT64  Value;

  Value = Fdt32ToCpu (Cells[0]);
  if (Count == 2) {
    Value = (Value << 32) | Fdt32ToCpu (Cells[1]);
  }

  return Value;
}

/** The hart clock reported in SMBIOS Type 4, in MHz.

  QEMU virt describes no hart clock in the Device Tree (no "clock-frequency"
  in the cpu nodes); the timebase is the only frequency it carries. A cpu
  node "clock-frequency" (Devicetree Specification v0.4, 3.8.1) is used when
  present; otherwise the timebase frequency, which on QEMU is nominal.

  @param [in]  Fdt  The Device Tree.

  @return The speed in MHz, at least 1.
**/
STATIC
UINT16
HartSpeedMhz (
  IN  CONST VOID  *Fdt
  )
{
  INT32         Cpus;
  INT32         Cpu;
  CONST UINT32  *Prop;
  INT32         Len;
  UINT64        Hz;

  Hz   = 0;
  Cpus = FdtPathOffset (Fdt, "/cpus");
  if (Cpus >= 0) {
    Cpu = FdtSubnodeOffsetNameLen (Fdt, Cpus, "cpu@0", 5);
    if (Cpu >= 0) {
      Prop = FdtGetProp (Fdt, Cpu, "clock-frequency", &Len);
      if ((Prop != NULL) && ((Len == 4) || (Len == 8))) {
        Hz = ReadCells (Prop, Len / 4);
      }
    }

    if (Hz == 0) {
      Prop = FdtGetProp (Fdt, Cpus, "timebase-frequency", &Len);
      if ((Prop != NULL) && ((Len == 4) || (Len == 8))) {
        Hz = ReadCells (Prop, Len / 4);
      }
    }
  }

  Hz = DivU64x32 (Hz, 1000000);
  if (Hz == 0) {
    return 1;
  }

  return (Hz > MAX_UINT16) ? MAX_UINT16 : (UINT16)Hz;
}

/** Give the physical-package node of the processor hierarchy its SMBIOS
    Type 4 fields, as the FDT parser adds it.

  @param [in]  Fdt   The Device Tree.
  @param [in]  Node  The node the parser adds.
  @param [in]  Token The node's token.

  @return The node to add instead (a filled-in copy) if Node is the physical
          package, otherwise Node itself.
**/
CONST CM_ARCH_COMMON_PROC_HIERARCHY_INFO *
RiscVVirtSmbiosPackageNode (
  IN  CONST VOID                                *Fdt,
  IN  CONST CM_ARCH_COMMON_PROC_HIERARCHY_INFO  *Node,
  IN  CM_OBJECT_TOKEN                           Token
  )
{
  UINT16  Speed;

  if (((Node->Flags & EFI_ACPI_6_3_PPTT_PACKAGE_PHYSICAL) == 0) ||
      (mPackageToken != CM_NULL_TOKEN))
  {
    return Node;
  }

  CopyMem (&mPackageNode, Node, sizeof (mPackageNode));
  mPackageToken = Token;

  AsciiStrCpyS (mPackageNode.SocketDesignation, SMBIOS_MAX_STRING_SIZE, "Socket 0");
  AsciiStrCpyS (mPackageNode.ProcessorManufacturer, SMBIOS_MAX_STRING_SIZE, "RISC-V");
  AsciiStrCpyS (mPackageNode.ProcessorVersion, SMBIOS_MAX_STRING_SIZE, "RV64 virt");
  //
  // RISC-V BRS Type 04: DWORD 0 = the package vendor's JEP-106 code (bits 6:0
  // the ID without parity, bits 31:7 the continuation count) -- the encoding
  // of the harts' mvendorid (RISC-V privileged spec) -- DWORD 1 = the
  // vendor's part version: none on a virtual platform.
  //
  mPackageNode.ProcessorId = SbiBaseValue (SBI_EXT_BASE_GET_MVENDORID) & MAX_UINT32;

  Speed                         = HartSpeedMhz (Fdt);
  mPackageNode.MaxSpeed         = Speed;
  mPackageNode.CurrentSpeed     = Speed;
  mPackageNode.ProcessorUpgrade = ProcessorUpgradeNone;
  return &mPackageNode;
}

/** Collect the memory ranges of the Device Tree's memory nodes.

  @param [in]  Fdt  The Device Tree.
**/
STATIC
VOID
ReadMemoryRanges (
  IN  CONST VOID  *Fdt
  )
{
  INT32         Node;
  CONST UINT32  *Reg;
  CONST UINT32  *Prop;
  INT32         Len;
  UINT32        AddrCells;
  UINT32        SizeCells;
  UINT32        Stride;
  INT32         Off;
  UINT64        Base;
  UINT64        Size;

  AddrCells = 2;
  SizeCells = 2;
  Prop      = FdtGetProp (Fdt, 0, "#address-cells", &Len);
  if ((Prop != NULL) && (Len == 4)) {
    AddrCells = Fdt32ToCpu (*Prop);
  }

  Prop = FdtGetProp (Fdt, 0, "#size-cells", &Len);
  if ((Prop != NULL) && (Len == 4)) {
    SizeCells = Fdt32ToCpu (*Prop);
  }

  if ((AddrCells < 1) || (AddrCells > 2) || (SizeCells < 1) || (SizeCells > 2)) {
    return;
  }

  Stride = (AddrCells + SizeCells) * sizeof (UINT32);
  Node   = FdtNodeOffsetByPropValue (Fdt, -1, "device_type", "memory", sizeof ("memory"));
  while (Node >= 0) {
    Reg = FdtGetProp (Fdt, Node, "reg", &Len);
    for (Off = 0; (Reg != NULL) && (Off + (INT32)Stride <= Len); Off += Stride) {
      Base = ReadCells (Reg + Off / sizeof (UINT32), AddrCells);
      Size = ReadCells (Reg + Off / sizeof (UINT32) + AddrCells, SizeCells);
      if ((Size == 0) || (mMemoryRangeCount == SMBIOS_MAX_MEMORY_RANGES)) {
        continue;
      }

      mMappedAddress[mMemoryRangeCount].StartingAddress = Base;
      mMappedAddress[mMemoryRangeCount].EndingAddress   = Base + Size - 1;
      mMemoryDevice[mMemoryRangeCount].Size             = Size;
      mMemoryRangeCount++;
    }

    Node = FdtNodeOffsetByPropValue (Fdt, Node, "device_type", "memory", sizeof ("memory"));
  }
}

/** Build the SMBIOS objects. Called once the repository is finalised.

  @param [in]  PlatformRepo  The platform repository.

  @retval EFI_SUCCESS    The objects are ready.
  @retval EFI_NOT_FOUND  The Device Tree lacks the harts or the memory.
**/
EFI_STATUS
RiscVVirtSmbiosInit (
  IN  EDKII_PLATFORM_REPOSITORY_INFO  *PlatformRepo
  )
{
  EFI_STATUS           Status;
  CM_OBJ_DESCRIPTOR    CmObjDesc;
  CM_RISCV_RINTC_INFO  *Rintc;
  CONST VOID           *Fdt;
  CONST UINT32         *Prop;
  INT32                Node;
  INT32                Len;
  UINT64               VendorId;
  UINT64               ArchId;
  UINT64               ImplId;
  UINT64               Total;
  UINT32               Index;

  Fdt = PlatformRepo->FdtBase;

  //
  // Type 0. KEY: SMBIOS ANNEX A 4.1.5: characteristics bits 3:0 zero and at
  // least one of bits 31:4 set. Extension byte 2 bit 3 = UEFI, bit 4 = the
  // tables describe a virtual machine.
  //
  mFwInfo.BiosInfoToken = SMBIOS_OBJ_TOKEN (mFwInfo);
  UnicodeStrToAsciiStrS (PcdGetPtr (PcdFirmwareVendor), mFwInfo.BiosVendor, SMBIOS_MAX_STRING_SIZE);
  UnicodeStrToAsciiStrS (PcdGetPtr (PcdFirmwareVersionString), mFwInfo.BiosVersion, SMBIOS_MAX_STRING_SIZE);
  UnicodeStrToAsciiStrS (PcdGetPtr (PcdFirmwareReleaseDateString), mFwInfo.BiosReleaseDate, SMBIOS_MAX_STRING_SIZE);
  Node = FdtNodeOffsetByCompatible (Fdt, -1, "cfi-flash");
  Prop = (Node >= 0) ? FdtGetProp (Fdt, Node, "reg", &Len) : NULL;
  if ((Prop != NULL) && (Len >= 16)) {
    mFwInfo.BiosSize = ReadCells (Prop + 2, 2);   // the first bank: the code
  }

  mFwInfo.BiosCharacteristics.PciIsSupported            = 1;
  mFwInfo.BiosCharacteristics.BiosIsUpgradable          = 1;
  mFwInfo.BiosCharacteristics.SelectableBootIsSupported = 1;
  mFwInfo.BIOSCharacteristicsExtensionBytes[0]          = BIT0;        // ACPI
  mFwInfo.BIOSCharacteristicsExtensionBytes[1]          = BIT3 | BIT4; // UEFI, virtual machine
  mFwInfo.SystemBiosMajorRelease                        = 0xFF;
  mFwInfo.SystemBiosMinorRelease                        = 0xFF;
  mFwInfo.ECFirmwareMajorRelease                        = 0xFF;
  mFwInfo.ECFirmwareMinorRelease                        = 0xFF;

  //
  // Type 1 and Type 3.
  //
  mSystemInfo.SystemInfoToken = SMBIOS_OBJ_TOKEN (mSystemInfo);
  AsciiStrCpyS (mSystemInfo.Manufacturer, SMBIOS_MAX_STRING_SIZE, "RISC-V");
  AsciiStrCpyS (mSystemInfo.ProductName, SMBIOS_MAX_STRING_SIZE, "RISC-V virt (DynamicTables)");
  AsciiStrCpyS (mSystemInfo.Family, SMBIOS_MAX_STRING_SIZE, "virt");
  CopyGuid (&mSystemInfo.Uuid, &mSystemUuid);
  mSystemInfo.WakeUpType = SystemWakeupTypePowerSwitch;

  mEnclosureInfo.SystemEnclosureToken = SMBIOS_OBJ_TOKEN (mEnclosureInfo);
  AsciiStrCpyS (mEnclosureInfo.Manufacturer, SMBIOS_MAX_STRING_SIZE, "RISC-V");
  mEnclosureInfo.Type             = MiscChassisTypeOther;
  mEnclosureInfo.BootUpState      = ChassisStateSafe;
  mEnclosureInfo.PowerSupplyState = ChassisStateSafe;
  mEnclosureInfo.ThermalState     = ChassisStateSafe;
  mEnclosureInfo.SecurityStatus   = ChassisSecurityStatusNone;

  mBootInfo.SystemBootInfoToken = SMBIOS_OBJ_TOKEN (mBootInfo);
  mBootInfo.BootStatus          = BootInformationStatusNoError;

  //
  // Types 16, 17, 19: one memory device per Device Tree memory range.
  //
  ReadMemoryRanges (Fdt);
  if (mMemoryRangeCount == 0) {
    DEBUG ((DEBUG_ERROR, "RiscVVirtCfgMgr: SMBIOS: no memory in the Device Tree\n"));
    return EFI_NOT_FOUND;
  }

  Total = 0;
  for (Index = 0; Index < mMemoryRangeCount; Index++) {
    Total += mMemoryDevice[Index].Size;
  }

  mMemoryArray.PhysMemArrayToken         = SMBIOS_OBJ_TOKEN (mMemoryArray);
  mMemoryArray.Location                  = MemoryArrayLocationSystemBoard;
  mMemoryArray.Use                       = MemoryArrayUseSystemMemory;
  mMemoryArray.MemoryErrorCorrectionType = MemoryErrorCorrectionNone;
  mMemoryArray.Size                      = Total;
  mMemoryArray.MemoryErrorInfoToken      = CM_NULL_TOKEN;
  mMemoryArray.NumberOfMemoryDevices     = (UINT16)mMemoryRangeCount;

  for (Index = 0; Index < mMemoryRangeCount; Index++) {
    mMemoryDevice[Index].MemoryDeviceInfoToken = SMBIOS_OBJ_TOKEN (mMemoryDevice[Index]);
    mMemoryDevice[Index].PhysicalArrayToken    = mMemoryArray.PhysMemArrayToken;
    mMemoryDevice[Index].MemoryErrorInfoToken  = CM_NULL_TOKEN;
    mMemoryDevice[Index].TotalWidth            = 64;
    mMemoryDevice[Index].DataWidth             = 64;
    mMemoryDevice[Index].FormFactor            = MemoryFormFactorOther;
    mMemoryDevice[Index].MemoryType            = MemoryTypeDram;
    mMemoryDevice[Index].MemoryTechnology      = MemoryTechnologyDram;
    mMemoryDevice[Index].VolatileSize          = mMemoryDevice[Index].Size;
    AsciiSPrint (mMemoryDevice[Index].DeviceLocator, SMBIOS_MAX_STRING_SIZE, "DIMM %u", Index);
    AsciiStrCpyS (mMemoryDevice[Index].BankLocator, SMBIOS_MAX_STRING_SIZE, "Bank 0");

    mMappedAddress[Index].MemoryArrayMappedAddressToken = SMBIOS_OBJ_TOKEN (mMappedAddress[Index]);
    mMappedAddress[Index].PhysMemArrayToken             = mMemoryArray.PhysMemArrayToken;
    mMappedAddress[Index].NumMemDevices                 = 1;
  }

  //
  // Type 44: one per hart (BRS SMBIOS_100), every one in the package node's
  // socket. KEY: the identification registers are read on the boot hart and
  // stand for every hart: the Server Platform requires homogeneous harts
  // (RVA_050) and a hart cannot read another's.
  //
  Status = DynamicPlatRepoGetObject (
             PlatformRepo->DynamicPlatformRepo,
             CREATE_CM_RISCV_OBJECT_ID (ERiscVObjRintcInfo),
             CM_NULL_TOKEN,
             &CmObjDesc
             );
  if (EFI_ERROR (Status) || (mPackageToken == CM_NULL_TOKEN)) {
    DEBUG ((DEBUG_ERROR, "RiscVVirtCfgMgr: SMBIOS: no harts or no package node\n"));
    return EFI_NOT_FOUND;
  }

  VendorId   = SbiBaseValue (SBI_EXT_BASE_GET_MVENDORID);
  ArchId     = SbiBaseValue (SBI_EXT_BASE_GET_MARCHID);
  ImplId     = SbiBaseValue (SBI_EXT_BASE_GET_MIMPID);
  Rintc      = (CM_RISCV_RINTC_INFO *)CmObjDesc.Data;
  mHartCount = MIN (CmObjDesc.Count, SMBIOS_MAX_HARTS);
  for (Index = 0; Index < mHartCount; Index++) {
    mRiscVBlock[Index].Revision = 0x0100;
    mRiscVBlock[Index].HartId   = Rintc[Index].HartId;
    mRiscVBlock[Index].VendorId = VendorId;
    mRiscVBlock[Index].ArchId   = ArchId;
    mRiscVBlock[Index].ImplId   = ImplId;

    mProcBlock[Index].Token                          = SMBIOS_OBJ_TOKEN (mProcBlock[Index]);
    mProcBlock[Index].ProcSocketToken                = mPackageToken;
    mProcBlock[Index].ProcArchType                   = ProcessorSpecificBlockArchTypeRiscVRV64;
    mProcBlock[Index].ArchProcessorSpecificDataToken = SMBIOS_OBJ_TOKEN (mRiscVBlock[Index]);
  }

  DEBUG ((
    DEBUG_INFO,
    "RiscVVirtCfgMgr: SMBIOS: %u harts, %u memory ranges (%lu MiB), mvendorid 0x%lx marchid 0x%lx mimpid 0x%lx\n",
    mHartCount,
    mMemoryRangeCount,
    RShiftU64 (Total, 20),
    VendorId,
    ArchId,
    ImplId
    ));
  mReady = TRUE;
  return EFI_SUCCESS;
}

/** Hand out an array of objects, or the one of them a token names.

  @retval EFI_SUCCESS    Found.
  @retval EFI_NOT_FOUND  The token names none of them.
**/
STATIC
EFI_STATUS
HandOut (
  IN      CM_OBJECT_ID       CmObjectId,
  IN      CM_OBJECT_TOKEN    Token,
  IN      VOID               *Array,
  IN      UINTN              ElemSize,
  IN      UINTN              Count,
  IN OUT  CM_OBJ_DESCRIPTOR  *CmObject
  )
{
  UINTN  Index;

  for (Index = 0; (Token != CM_NULL_TOKEN) && (Index < Count); Index++) {
    if (Token == (CM_OBJECT_TOKEN)((UINTN)Array + Index * ElemSize)) {
      Array = (UINT8 *)Array + Index * ElemSize;
      Count = 1;
      break;
    }
  }

  if ((Token != CM_NULL_TOKEN) && (Count != 1)) {
    return EFI_NOT_FOUND;
  }

  CmObject->ObjectId = CmObjectId;
  CmObject->Size     = (UINT32)(ElemSize * Count);
  CmObject->Data     = Array;
  CmObject->Count    = (UINT32)Count;
  return EFI_SUCCESS;
}

/** Answer a Configuration Manager query for an SMBIOS object.

  @param [in]      CmObjectId  The object ID.
  @param [in]      Token       CM_NULL_TOKEN or the token of one object.
  @param [in, out] CmObject    The descriptor to fill in.

  @retval EFI_SUCCESS      The object is an SMBIOS object of this file.
  @retval EFI_UNSUPPORTED  It is not one: ask the repository.
  @retval EFI_NOT_FOUND    It is one, but the token names none.
**/
EFI_STATUS
RiscVVirtSmbiosGetObject (
  IN      CM_OBJECT_ID       CmObjectId,
  IN      CM_OBJECT_TOKEN    Token,
  IN OUT  CM_OBJ_DESCRIPTOR  *CmObject
  )
{
  if (!mReady) {
    return EFI_UNSUPPORTED;
  }

  switch (CmObjectId) {
    case CREATE_CM_STD_OBJECT_ID (EStdObjSmbiosTableList):
      return HandOut (CmObjectId, CM_NULL_TOKEN, mSmbiosTableList, sizeof (mSmbiosTableList[0]), ARRAY_SIZE (mSmbiosTableList), CmObject);
    case CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjPlatformFwInfo):
      return HandOut (CmObjectId, Token, &mFwInfo, sizeof (mFwInfo), 1, CmObject);
    case CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjSystemInfo):
      return HandOut (CmObjectId, Token, &mSystemInfo, sizeof (mSystemInfo), 1, CmObject);
    case CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjSystemEnclosureInfo):
      return HandOut (CmObjectId, Token, &mEnclosureInfo, sizeof (mEnclosureInfo), 1, CmObject);
    case CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjSystemBootInfo):
      return HandOut (CmObjectId, Token, &mBootInfo, sizeof (mBootInfo), 1, CmObject);
    case CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjPhysicalMemoryArray):
      return HandOut (CmObjectId, Token, &mMemoryArray, sizeof (mMemoryArray), 1, CmObject);
    case CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjMemoryDeviceInfo):
      return HandOut (CmObjectId, Token, mMemoryDevice, sizeof (mMemoryDevice[0]), mMemoryRangeCount, CmObject);
    case CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjMemoryArrayMappedAddress):
      return HandOut (CmObjectId, Token, mMappedAddress, sizeof (mMappedAddress[0]), mMemoryRangeCount, CmObject);
    case CREATE_CM_ARCH_COMMON_OBJECT_ID (EArchCommonObjProcessorSpecificBlockInfo):
      return HandOut (CmObjectId, Token, mProcBlock, sizeof (mProcBlock[0]), mHartCount, CmObject);
    case CREATE_CM_RISCV_OBJECT_ID (ERiscVObjProcessorSpecificBlockInfo):
      return HandOut (CmObjectId, Token, mRiscVBlock, sizeof (mRiscVBlock[0]), mHartCount, CmObject);
    default:
      return EFI_UNSUPPORTED;
  }
}
