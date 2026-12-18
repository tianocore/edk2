/** @file
  SSDT CXL Osc (Operating System Capabilities)

  Copyright (c) 2026, Google LLC. All rights reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Reference(s):
  - CXL 3.1 Specification, Section 9.18.2
  - PCI Firmware Specification - Revision 3.3
  - ACPI 6.6 specification
**/

DefinitionBlock ("SsdtCxlOsc.aml", "SSDT", 2, "GOOGLE", "CXL-OSC", 1) {
  // This table is just a template and is never installed as a table.
  // The _OSC method below is extracted and attached to each CXL host bridge
  // (ACPI0016) device node at runtime.
  Method (_OSC, 4, Serialized) {
    Name (SUPP, Zero)  // PCIe Support Field value
    Name (CTRL, Zero)  // PCIe Control Field value
    Name (SUPC, Zero)  // CXL Support Field value
    Name (CTRC, Zero)  // CXL Control Field value
    // CXL _OSC Control Field (CDW5) mask, patched from PcdCxlOscControlMask.
    // Per CXL 3.1 Section 9.18.2 (Table 9-29):
    //   BIT0:     CXL Memory Error Reporting Control
    //   BITS31:1: Reserved (must be cleared to 0)
    Name (CMSK, 0x01)

    CreateDWordField (Arg3, 0, CDW1)

    // Check for CXL UUID (CXL 3.1 Section 9.18.2)
    If (LEqual (Arg0, ToUUID ("68F2D50B-C469-4D8A-BD3D-941A103FD3FC"))) {
      // Validate buffer length (5 DWORDs per CXL 3.1 Table 9-26)
      If (LLess (Arg2, 5)) {
        Or (CDW1, 0x02, CDW1)
        Return (Arg3)
      }

      // Create DWord-addressable fields from the Capabilities Buffer
      // 5 DWORDs per CXL 3.1 Table 9-26
      CreateDWordField (Arg3, 4, CDW2)
      CreateDWordField (Arg3, 8, CDW3)
      CreateDWordField (Arg3, 12, CDW4)
      CreateDWordField (Arg3, 16, CDW5)

      // Save Capabilities DWords
      Store (CDW2, SUPP)
      Store (CDW3, CTRL)
      Store (CDW4, SUPC)
      Store (CDW5, CTRC)

      // PCIe Control (CDW3):
      // Only allow native hot plug control if OS supports:
      // * ASPM
      // * Clock PM
      // * MSI/MSI-X
      If (LNotEqual (And (SUPP, 0x16), 0x16)) {
        And (CTRL, 0x1E, CTRL)
      }

      // Never allow SHPC (no SHPC controller in this system)
      And (CTRL, 0x1D, CTRL)

      // CXL Control (CDW5):
      // Apply platform-configurable policy mask (PcdCxlOscControlMask)
      And (CTRC, CMSK, CTRC)

      // Check for unknown revision
      If (LNotEqual (Arg1, One)) {
        Or (CDW1, 0x08, CDW1)
      }

      // Set Capabilities Masked bit if we changed anything
      If (LOr (LNotEqual (CDW3, CTRL), LNotEqual (CDW5, CTRC))) {
        Or (CDW1, 0x10, CDW1)
      }

      // Update the buffer with masked values
      Store (CTRL, CDW3)
      Store (CTRC, CDW5)
      Return (Arg3)
    } ElseIf (LEqual (Arg0, ToUUID ("33DB4D5B-1FF7-401C-9657-7441C03DD766"))) {
      // Handle PCIe UUID - required since a CXL host bridge is also a PCIe
      // host bridge (PCI Firmware Specification Revision 3.3)
      If (LLess (Arg2, 3)) {
        Or (CDW1, 0x02, CDW1)
        Return (Arg3)
      }

      CreateDWordField (Arg3, 4, PDW2)
      CreateDWordField (Arg3, 8, PDW3)

      Store (PDW2, SUPP)
      Store (PDW3, CTRL)

      If (LNotEqual (And (SUPP, 0x16), 0x16)) {
        And (CTRL, 0x1E, CTRL)
      }

      And (CTRL, 0x1D, CTRL)

      If (LNotEqual (Arg1, One)) {
        Or (CDW1, 0x08, CDW1)
      }

      If (LNotEqual (PDW3, CTRL)) {
        Or (CDW1, 0x10, CDW1)
      }

      Store (CTRL, PDW3)
      Return (Arg3)
    } Else {
      // Unrecognized UUID
      Or (CDW1, 4, CDW1)
      Return (Arg3)
    }
  } // End _OSC
}
