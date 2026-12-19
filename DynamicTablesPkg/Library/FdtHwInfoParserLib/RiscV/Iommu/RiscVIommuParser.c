/** @file
  RISC-V IOMMU parser: builds the RIMT Configuration Manager objects.

  Copyright (c) Microsoft Corporation.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Reference(s):
  - RISC-V IO Mapping Table (RIMT) Specification, Version v1.0
  - Linux kernel Documentation/devicetree/bindings/iommu/riscv,iommu.yaml
  - Linux kernel Documentation/devicetree/bindings/pci/pci-iommu.yaml
**/

#include <Library/FdtLib.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include "FdtHwInfoParser.h"
#include "CmObjectDescUtility.h"
#include "FdtUtility.h"
#include "RiscV/Iommu/RiscVIommuParser.h"

/// Most IOMMUs one Device Tree may describe.
#define MAX_RIMT_IOMMU_NODES  8

/// Most interrupt wires of one IOMMU (cq, fq, pm, pq: riscv,iommu.yaml).
#define MAX_RIMT_WIRES  4

/// Most "iommu-map" entries of one host bridge.
#define MAX_RIMT_ID_MAPS  16

/// ACPI _HID of a platform RISC-V IOMMU, as Linux 6.19's platform driver matches it.
#define RIMT_PLATFORM_IOMMU_HID  "RSCV0004"

STATIC CONST COMPATIBILITY_STR  IommuPlatformCompatibleStr[] = {
  { "riscv,iommu" }
};

STATIC CONST COMPATIBILITY_INFO  IommuPlatformCompatibleInfo = {
  ARRAY_SIZE (IommuPlatformCompatibleStr),
  IommuPlatformCompatibleStr
};

STATIC CONST COMPATIBILITY_STR  IommuPciCompatibleStr[] = {
  { "riscv,pci-iommu" }
};

STATIC CONST COMPATIBILITY_INFO  IommuPciCompatibleInfo = {
  ARRAY_SIZE (IommuPciCompatibleStr),
  IommuPciCompatibleStr
};

STATIC CONST COMPATIBILITY_STR  PciHostCompatibleStr[] = {
  { "pci-host-ecam-generic" }
};

STATIC CONST COMPATIBILITY_INFO  PciHostCompatibleInfo = {
  ARRAY_SIZE (PciHostCompatibleStr),
  PciHostCompatibleStr
};

/// An IOMMU found in the Device Tree: its phandle and the token of its CmObj.
typedef struct {
  UINT32             Phandle;
  CM_OBJECT_TOKEN    Token;
} RIMT_IOMMU_REF;

/** Write the 8-character, upper-case hexadecimal form of a 32-bit value.

  @param [in]  Value  The value.
  @param [out] Out    8 characters, not NULL terminated.
**/
STATIC
VOID
HexId (
  IN  UINT32  Value,
  OUT CHAR8   *Out
  )
{
  STATIC CONST CHAR8  Digits[] = "0123456789ABCDEF";
  UINTN               Index;

  for (Index = 0; Index < 8; Index++) {
    Out[Index] = Digits[(Value >> (28 - 4 * Index)) & 0xF];
  }
}

/** The PCIe segment of a host bridge: its "linux,pci-domain", else 0.

  NOTE: PciConfigSpaceParser numbers bridges without the property in
  order; with one host bridge both give 0.

  @param [in] Fdt   Pointer to a Flattened Device Tree.
  @param [in] Host  The host bridge node.

  @return The segment number.
**/
STATIC
UINT16
HostSegment (
  IN CONST VOID  *Fdt,
  IN INT32       Host
  )
{
  CONST UINT32  *Data;
  INT32         Size;

  Data = FdtGetProp (Fdt, Host, "linux,pci-domain", &Size);
  if ((Data == NULL) || (Size != sizeof (UINT32))) {
    return 0;
  }

  return (UINT16)Fdt32ToCpu (*Data);
}

/** Convert a Device Tree interrupt type to RIMT Interrupt Wire flags.

  KEY: RIMT Table 4 encodes bit 0 = 1 for LEVEL and bit 1 = 1 for ACTIVE
  HIGH, the opposite sense of the ACPI MADT-style flags FdtGetInterruptFlags
  returns (bit 0 = edge, bit 1 = active low).

  @param [in] Data   Decoded interrupt cells.
  @param [in] Cells  Number of cells.

  @return The RIMT flags.
**/
STATIC
UINT32
RimtWireFlags (
  IN CONST UINT32  *Data,
  IN UINT32        Cells
  )
{
  UINT32  AcpiFlags;

  AcpiFlags = FdtGetInterruptFlags (Data, Cells);
  return ((AcpiFlags & BIT0) ? 0 : BIT0) | ((AcpiFlags & BIT1) ? 0 : BIT1);
}

/** Add a platform IOMMU ("riscv,iommu") and its wired interrupts.

  @param [in]  FdtParserHandle  A handle to the parser instance.
  @param [in]  Node             The IOMMU node.
  @param [out] Token            The token of the new CmObj.

  @retval EFI_SUCCESS  Added.
**/
STATIC
EFI_STATUS
AddPlatformIommu (
  IN  CONST FDT_HW_INFO_PARSER_HANDLE  FdtParserHandle,
  IN        INT32                      Node,
  OUT       CM_OBJECT_TOKEN            *Token
  )
{
  EFI_STATUS                         Status;
  CONST VOID                         *Fdt;
  CM_RISCV_RIMT_IOMMU_INFO           Iommu;
  CM_RISCV_RIMT_INTERRUPT_WIRE_INFO  Wires[MAX_RIMT_WIRES];
  INT32                              IntcNode;
  CONST UINT32                       *IrqData;
  INT32                              IrqCells;
  UINT32                             Count;

  Fdt = FdtParserHandle->Fdt;
  ZeroMem (&Iommu, sizeof (Iommu));
  CopyMem (Iommu.HardwareId, RIMT_PLATFORM_IOMMU_HID, RISCV_HWID_LENGTH);
  Status = FdtGetTranslatedReg (Fdt, Node, 0, &Iommu.BaseAddress, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Count = 0;
  if (FdtNodeHasProperty (Fdt, Node, "interrupts")) {
    Status = FdtGetIntControllerNode (Fdt, Node, &IntcNode);
    if (EFI_ERROR (Status)) {
      return Status;
    }

    while (Count < MAX_RIMT_WIRES) {
      Status = FdtResolveInterrupt (Fdt, Node, Count, &IrqData, &IrqCells);
      if (EFI_ERROR (Status)) {
        break;
      }

      Wires[Count].InterruptNumber = FdtConvertToGsi (IntcNode, FdtGetInterruptId (IrqData, IrqCells));
      Wires[Count].Flags           = RimtWireFlags (IrqData, IrqCells);
      Count++;
    }
  }

  Iommu.InterruptWireCount = Count;
  if (Count > 0) {
    Status = AddSingleCmObjArray (
               FdtParserHandle,
               CREATE_CM_RISCV_OBJECT_ID (ERiscVObjRimtInterruptWireInfo),
               Wires,
               Count * sizeof (Wires[0]),
               Count,
               &Iommu.InterruptWireToken
               );
    if (EFI_ERROR (Status)) {
      return Status;
    }
  }

  return AddSingleCmObj (
           FdtParserHandle,
           CREATE_CM_RISCV_OBJECT_ID (ERiscVObjRimtIommuInfo),
           &Iommu,
           sizeof (Iommu),
           Token
           );
}

/** The PCI Vendor ID + Device ID of a PCI device node, from the Device Tree.

  Looks for a "pciVVVV,DDDD" entry in "compatible" (the IEEE 1275 PCI bus
  binding's device compatible), else "vendor-id" + "device-id" properties.

  KEY: the parser does not read the function's configuration space: the
  ECAM window is not mapped when the Configuration Manager runs (a load
  there faults on RISC-V DXE), so the Device Tree is the only source.

  @param [in]  Fdt           Pointer to a Flattened Device Tree.
  @param [in]  Node          The PCI device node.
  @param [out] VendorDevice  Vendor ID in bits [31:16], Device ID in [15:0].

  @retval EFI_SUCCESS    Found.
  @retval EFI_NOT_FOUND  The node names neither.
**/
STATIC
EFI_STATUS
PciNodeIds (
  IN  CONST VOID    *Fdt,
  IN        INT32   Node,
  OUT       UINT32  *VendorDevice
  )
{
  CONST CHAR8   *Compat;
  CONST UINT32  *Vendor;
  CONST UINT32  *Device;
  INT32         Size;
  INT32         Pos;
  UINTN         Len;
  UINTN         Vid;
  UINTN         Did;
  CHAR8         *End;

  Compat = FdtGetProp (Fdt, Node, "compatible", &Size);
  for (Pos = 0; (Compat != NULL) && (Pos < Size); Pos += (INT32)Len + 1) {
    Len = AsciiStrnLenS (Compat + Pos, Size - Pos);
    if ((Len > 3) && (AsciiStrnCmp (Compat + Pos, "pci", 3) == 0) &&
        !EFI_ERROR (AsciiStrHexToUintnS (Compat + Pos + 3, &End, &Vid)) &&
        (*End == ',') &&
        !EFI_ERROR (AsciiStrHexToUintnS (End + 1, &End, &Did)) &&
        (Vid <= MAX_UINT16) && (Did <= MAX_UINT16))
    {
      *VendorDevice = ((UINT32)Vid << 16) | (UINT32)Did;
      return EFI_SUCCESS;
    }
  }

  Vendor = FdtGetProp (Fdt, Node, "vendor-id", &Size);
  if ((Vendor != NULL) && (Size == sizeof (UINT32))) {
    Device = FdtGetProp (Fdt, Node, "device-id", &Size);
    if ((Device != NULL) && (Size == sizeof (UINT32))) {
      *VendorDevice = ((Fdt32ToCpu (*Vendor) & 0xFFFF) << 16) | (Fdt32ToCpu (*Device) & 0xFFFF);
      return EFI_SUCCESS;
    }
  }

  return EFI_NOT_FOUND;
}

/** Add a PCIe IOMMU ("riscv,pci-iommu", a child of its host bridge).

  The Hardware ID is the function's Vendor ID + Device ID (RIMT Table 3)
  when the Device Tree gives them (PciNodeIds); otherwise it is left zero
  and a warning is printed (Linux matches a PCIe IOMMU by segment and BDF).

  @param [in]  FdtParserHandle  A handle to the parser instance.
  @param [in]  Node             The IOMMU node.
  @param [out] Token            The token of the new CmObj.

  @retval EFI_SUCCESS  Added.
**/
STATIC
EFI_STATUS
AddPciIommu (
  IN  CONST FDT_HW_INFO_PARSER_HANDLE  FdtParserHandle,
  IN        INT32                      Node,
  OUT       CM_OBJECT_TOKEN            *Token
  )
{
  CONST VOID                *Fdt;
  CM_RISCV_RIMT_IOMMU_INFO  Iommu;
  INT32                     Host;
  CONST UINT32              *Reg;
  INT32                     Size;
  UINT32                    VendorDevice;

  Fdt  = FdtParserHandle->Fdt;
  Host = FdtParentOffset (Fdt, Node);
  if ((Host < 0) || !FdtNodeIsCompatible (Fdt, Host, &PciHostCompatibleInfo)) {
    return EFI_INVALID_PARAMETER;
  }

  // PCI "reg" phys.hi: bus [23:16], device [15:11], function [10:8].
  Reg = FdtGetProp (Fdt, Node, "reg", &Size);
  if ((Reg == NULL) || (Size < (INT32)sizeof (UINT32))) {
    return EFI_INVALID_PARAMETER;
  }

  ZeroMem (&Iommu, sizeof (Iommu));
  Iommu.Flags             = BIT0;
  Iommu.PcieSegmentNumber = HostSegment (Fdt, Host);
  Iommu.PcieBdf           = (UINT16)(Fdt32ToCpu (Reg[0]) >> 8);

  if (!EFI_ERROR (PciNodeIds (Fdt, Node, &VendorDevice))) {
    HexId (VendorDevice, Iommu.HardwareId);
  } else {
    DEBUG ((
      DEBUG_WARN,
      "RIMT: PCIe IOMMU at BDF 0x%x: no PCI IDs in the Device Tree, Hardware ID left zero\n",
      Iommu.PcieBdf
      ));
  }

  return AddSingleCmObj (
           FdtParserHandle,
           CREATE_CM_RISCV_OBJECT_ID (ERiscVObjRimtIommuInfo),
           &Iommu,
           sizeof (Iommu),
           Token
           );
}

/** Add a PCIe root complex node for a host bridge with an "iommu-map".

  iommu-map entries are (rid-base, iommu-phandle, iommu-base, length) with
  #iommu-cells = 1 (pci-iommu.yaml); "length" is a count, like RIMT Table 6's
  Number of IDs.

  @param [in] FdtParserHandle  A handle to the parser instance.
  @param [in] Host             The host bridge node.
  @param [in] Refs             The IOMMUs found.
  @param [in] RefCount         Their number.

  @retval EFI_SUCCESS    Added.
  @retval EFI_NOT_FOUND  The map names an IOMMU the parser did not find.
**/
STATIC
EFI_STATUS
AddPcieRc (
  IN  CONST FDT_HW_INFO_PARSER_HANDLE  FdtParserHandle,
  IN        INT32                      Host,
  IN  CONST RIMT_IOMMU_REF             *Refs,
  IN        UINT32                     RefCount
  )
{
  EFI_STATUS                     Status;
  CONST VOID                     *Fdt;
  CONST UINT32                   *Map;
  INT32                          Size;
  UINT32                         Count;
  UINT32                         Index;
  UINT32                         Ref;
  UINT32                         Phandle;
  CM_RISCV_RIMT_ID_MAPPING_INFO  Maps[MAX_RIMT_ID_MAPS];
  CM_RISCV_RIMT_PCIE_RC_INFO     Rc;

  Fdt = FdtParserHandle->Fdt;
  Map = FdtGetProp (Fdt, Host, "iommu-map", &Size);
  if ((Map == NULL) || (Size <= 0) || ((Size % (4 * sizeof (UINT32))) != 0)) {
    return EFI_NOT_FOUND;
  }

  Count = Size / (4 * sizeof (UINT32));
  if (Count > MAX_RIMT_ID_MAPS) {
    return EFI_UNSUPPORTED;
  }

  for (Index = 0; Index < Count; Index++) {
    Phandle = Fdt32ToCpu (Map[4 * Index + 1]);
    for (Ref = 0; Ref < RefCount; Ref++) {
      if (Refs[Ref].Phandle == Phandle) {
        break;
      }
    }

    if (Ref == RefCount) {
      DEBUG ((DEBUG_ERROR, "RIMT: iommu-map entry %d names phandle 0x%x, no IOMMU\n", Index, Phandle));
      return EFI_NOT_FOUND;
    }

    Maps[Index].SourceIdBase            = Fdt32ToCpu (Map[4 * Index]);
    Maps[Index].DestinationDeviceIdBase = Fdt32ToCpu (Map[4 * Index + 2]);
    Maps[Index].NumIds                  = Fdt32ToCpu (Map[4 * Index + 3]);
    Maps[Index].IommuToken              = Refs[Ref].Token;
    Maps[Index].Flags                   = 0;
  }

  ZeroMem (&Rc, sizeof (Rc));
  Rc.PcieSegmentNumber = HostSegment (Fdt, Host);
  Rc.IdMappingCount    = Count;
  Status               = AddSingleCmObjArray (
                           FdtParserHandle,
                           CREATE_CM_RISCV_OBJECT_ID (ERiscVObjRimtIdMappingInfo),
                           Maps,
                           Count * sizeof (Maps[0]),
                           Count,
                           &Rc.IdMappingToken
                           );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  return AddSingleCmObj (
           FdtParserHandle,
           CREATE_CM_RISCV_OBJECT_ID (ERiscVObjRimtPcieRcInfo),
           &Rc,
           sizeof (Rc),
           NULL
           );
}

/** RISC-V IOMMU parser: RIMT objects for every enabled "riscv,iommu" and
    "riscv,pci-iommu" node and every PCIe host bridge with an "iommu-map".

  @param [in]  FdtParserHandle  A handle to the parser instance.
  @param [in]  FdtBranch        When searching for DT node name, restrict
                                the search to this Device Tree branch.

  @retval EFI_SUCCESS       The function completed successfully.
  @retval EFI_NOT_FOUND     No IOMMU in the Device Tree.
  @retval EFI_UNSUPPORTED   Too many IOMMUs or map entries.
**/
EFI_STATUS
EFIAPI
RiscVIommuParser (
  IN  CONST FDT_HW_INFO_PARSER_HANDLE  FdtParserHandle,
  IN        INT32                      FdtBranch
  )
{
  EFI_STATUS      Status;
  CONST VOID      *Fdt;
  INT32           Node;
  UINT32          Pass;
  UINT32          RefCount;
  RIMT_IOMMU_REF  Refs[MAX_RIMT_IOMMU_NODES];

  if (FdtParserHandle == NULL) {
    ASSERT (0);
    return EFI_INVALID_PARAMETER;
  }

  Fdt      = FdtParserHandle->Fdt;
  RefCount = 0;
  for (Pass = 0; Pass < 2; Pass++) {
    Node = FdtBranch;
    while (TRUE) {
      Status = FdtGetNextCompatNodeInBranch (
                 Fdt,
                 FdtBranch,
                 (Pass == 0) ? &IommuPlatformCompatibleInfo : &IommuPciCompatibleInfo,
                 &Node
                 );
      if (Status == EFI_NOT_FOUND) {
        break;
      }

      if (EFI_ERROR (Status)) {
        return Status;
      }

      if (!FdtNodeIsEnabled (Fdt, Node)) {
        continue;
      }

      if (RefCount == MAX_RIMT_IOMMU_NODES) {
        return EFI_UNSUPPORTED;
      }

      Refs[RefCount].Phandle = FdtGetPhandle (Fdt, Node);
      Status                 = (Pass == 0) ?
                               AddPlatformIommu (FdtParserHandle, Node, &Refs[RefCount].Token) :
                               AddPciIommu (FdtParserHandle, Node, &Refs[RefCount].Token);
      if (EFI_ERROR (Status)) {
        return Status;
      }

      RefCount++;
    }
  }

  if (RefCount == 0) {
    return EFI_NOT_FOUND;
  }

  Node = FdtBranch;
  while (TRUE) {
    Status = FdtGetNextCompatNodeInBranch (Fdt, FdtBranch, &PciHostCompatibleInfo, &Node);
    if (Status == EFI_NOT_FOUND) {
      break;
    }

    if (EFI_ERROR (Status)) {
      return Status;
    }

    Status = AddPcieRc (FdtParserHandle, Node, Refs, RefCount);
    if (EFI_ERROR (Status) && (Status != EFI_NOT_FOUND)) {
      return Status;
    }
  }

  return EFI_SUCCESS;
}
