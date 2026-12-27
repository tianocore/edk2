/** @file
  SSDT Pci Osc (Operating System Capabilities)

  Copyright (c) 2021, Arm Limited. All rights reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Reference(s):
  - PCI Firmware Specification - Revision 3.3
  - ACPI 6.4 specification:
   - s6.2.13 "_PRT (PCI Routing Table)"
   - s6.1.1 "_ADR (Address)"
  - linux kernel code
**/

DefinitionBlock ("SsdtPciOsc.aml", "SSDT", 2, "ARMLTD", "PCI-OSC", 1) {

  // This table is just a template and is never installed as a table.
  // Pci devices are dynamically created at runtime as:
  // ASL:
  // Device (PCIx) {
  //   ...
  // }
  // and the _OSC method available below is appended to the PCIx device as:
  // ASL:
  // Device (PCIx) {
  //   ...
  //   Method (_OSC, 4 {
  //    ...
  //   })
  // }
  Method (_OSC, 4) {
    //
    // OS Control Handoff
    //
    Name (SUPP, Zero) // PCI _OSC Support Field value
    Name (CTRL, Zero) // PCI _OSC Control Field value

    // Create DWord-addressable fields from the Capabilities Buffer
    CreateDWordField (Arg3, 0, CDW1)
    CreateDWordField (Arg3, 4, CDW2)
    CreateDWordField (Arg3, 8, CDW3)

    // Check for proper UUID
    If (LEqual (Arg0,ToUUID ("33DB4D5B-1FF7-401C-9657-7441C03DD766"))) {

      // Save Capabilities DWord2 & 3
      Store (CDW2, SUPP)
      Store (CDW3, CTRL)

      // This template only negotiates control. The platform must ensure
      // proper LTR initialization on all applicable devices for bit 5.
      // When granting bit 7, firmware must clear DPC ERR_COR Enable on
      // all DPC-capable ports and leave DPC registers untouched after
      // handoff. Use a platform-specific instance if _OSC must program
      // hardware or if firmware retains DPC and therefore also AER.

      // PCI Firmware Specification 3.3, Tables 4-5 and 4-6.
      // Exclude surprise removal error notification suppression (bit 6),
      // SFI control (bit 9) and reserved bits (31:10).
      And (CTRL, 0x01BF, CTRL)

      // Only allow native hot plug control if OS supports:
      // * ASPM
      // * Clock PM
      // * MSI/MSI-X
      If (LNotEqual (And (SUPP, 0x16), 0x16)) {
        And (CTRL, Not (One), CTRL)
      }

      // PCI Firmware Specification 3.3, Section 4.5.2.4.
      // Native PCIe hot plug, PME, AER, LTR, DPC and Completion Timeout
      // require PCIe Capability control (bits 0, 2, 3, 5, 7 and 8).
      If (LNot (And (CTRL, 0x10))) {
        And (CTRL, Not (0x01AD), CTRL)
      }

      // DPC also requires AER control.
      If (LNot (And (CTRL, 0x08))) {
        And (CTRL, Not (0x80), CTRL)
      }

      If (LNotEqual (Arg1, One)) {  // Unknown revision
        Or (CDW1, 0x08, CDW1)
      }

      If (LNotEqual (CDW3, CTRL)) {  // Capabilities bits were masked
        Or (CDW1, 0x10, CDW1)
      }

      // Update DWORD3 in the buffer
      Store (CTRL,CDW3)
      Return (Arg3)
    } Else {
      Or (CDW1, 4, CDW1) // Unrecognized UUID
      Return (Arg3)
    } // If
  } // _OSC
}
