/** @file
  MADT table parser

  Copyright (c) 2016 - 2026, Arm Limited. All rights reserved.
  Copyright (c) 2022, AMD Incorporated. All rights reserved.
  Copyright (c) 2024, Loongson Technology Corporation Limited. All rights reserved.
  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Reference(s):
    - ACPI 6.3 Specification - January 2019
    - Arm Generic Interrupt Controller Architecture Specification,
      GIC architecture version 3 and version 4, issue E
    - Arm Server Base System Architecture 5.0
**/

#include <IndustryStandard/Acpi.h>
#include <Library/UefiLib.h>
#include "AcpiParser.h"
#include "AcpiTableParser.h"
#include "AcpiViewConfig.h"
#include "MadtParser.h"

// Local Variables
STATIC CONST UINT8                   *MadtInterruptControllerType;
STATIC CONST UINT8                   *MadtInterruptControllerLength;
STATIC ACPI_DESCRIPTION_HEADER_INFO  AcpiHdrInfo;

/**
  This function validates the System Vector Base in the GICD.

  @param [in] Ptr     Pointer to the start of the field data.
  @param [in] Length  Length of the field.
  @param [in] Context Pointer to context specific information e.g. this
                      could be a pointer to the ACPI table header.
**/
STATIC
VOID
EFIAPI
ValidateGICDSystemVectorBase (
  IN UINT8   *Ptr,
  IN UINT32  Length,
  IN VOID    *Context
  )
{
  if (*(UINT32 *)Ptr != 0) {
    IncrementErrorCount ();
    Print (
      L"\nERROR: System Vector Base must be zero."
      );
  }
}

/**
  This function validates the SPE Overflow Interrupt in the GICC.

  @param [in] Ptr     Pointer to the start of the field data.
  @param [in] Length  Length of the field.
  @param [in] Context Pointer to context specific information e.g. this
                      could be a pointer to the ACPI table header.
**/
STATIC
VOID
EFIAPI
ValidateSpeOverflowInterrupt (
  IN UINT8   *Ptr,
  IN UINT32  Length,
  IN VOID    *Context
  )
{
  UINT16  SpeOverflowInterrupt;

  SpeOverflowInterrupt = *(UINT16 *)Ptr;

  // SPE not supported by this processor
  if (SpeOverflowInterrupt == 0) {
    return;
  }

  if ((SpeOverflowInterrupt < ARM_PPI_ID_MIN) ||
      ((SpeOverflowInterrupt > ARM_PPI_ID_MAX) &&
       (SpeOverflowInterrupt < ARM_PPI_ID_EXTENDED_MIN)) ||
      (SpeOverflowInterrupt > ARM_PPI_ID_EXTENDED_MAX))
  {
    IncrementErrorCount ();
    Print (
      L"\nERROR: SPE Overflow Interrupt ID of %d is not in the allowed PPI ID "
      L"ranges of %d-%d or %d-%d (for GICv3.1 - 4).",
      SpeOverflowInterrupt,
      ARM_PPI_ID_MIN,
      ARM_PPI_ID_MAX,
      ARM_PPI_ID_EXTENDED_MIN,
      ARM_PPI_ID_EXTENDED_MAX
      );
  } else if (SpeOverflowInterrupt != ARM_PPI_ID_PMBIRQ) {
    IncrementWarningCount ();
    Print (
      L"\nWARNING: SPE Overflow Interrupt ID of %d is not compliant with SBSA "
      L"Level 3 PPI ID assignment: %d.",
      SpeOverflowInterrupt,
      ARM_PPI_ID_PMBIRQ
      );
  }
}

/**
  This function validates the TRBE Interrupt in the GICC.

  @param [in] Ptr     Pointer to the start of the field data.
  @param [in] Length  Length of the field.
  @param [in] Context Pointer to context specific information e.g. this
                      could be a pointer to the ACPI table header.
**/
STATIC
VOID
EFIAPI
ValidateTrbeInterrupt (
  IN UINT8   *Ptr,
  IN UINT32  Length,
  IN VOID    *Context
  )
{
  UINT16  TrbeInterrupt;

  TrbeInterrupt = *(UINT16 *)Ptr;

  // SPE not supported by this processor
  if (TrbeInterrupt == 0) {
    return;
  }

  if ((TrbeInterrupt < ARM_PPI_ID_MIN) ||
      ((TrbeInterrupt > ARM_PPI_ID_MAX) &&
       (TrbeInterrupt < ARM_PPI_ID_EXTENDED_MIN)) ||
      (TrbeInterrupt > ARM_PPI_ID_EXTENDED_MAX))
  {
    IncrementErrorCount ();
    Print (
      L"\nERROR: TRBE Interrupt ID of %d is not in the allowed PPI ID "
      L"ranges of %d-%d or %d-%d (for GICv3.1 - 4).",
      TrbeInterrupt,
      ARM_PPI_ID_MIN,
      ARM_PPI_ID_MAX,
      ARM_PPI_ID_EXTENDED_MIN,
      ARM_PPI_ID_EXTENDED_MAX
      );
  }
}

/**
  This function dumps the GICC Flags fields.
  Format string is 2 fields separated by a \0 mapping to 0 or > 0 of
  the buffer field bit.

  @param [in] Format Format string that is the list of strings to
                     map values to.
  @param [in] Ptr    Pointer to the start of the buffer.
  @param [in] Length Length of the field.
**/
STATIC
VOID
EFIAPI
DumpValue (
  IN CONST CHAR16  *Format,
  IN UINT8         *Ptr,
  IN UINT32        Length OPTIONAL
  )
{
  UINT32        Value;
  UINTN         Len;
  CONST CHAR16  *Format_Alt;

  Len        = StrLen (Format);
  Format_Alt = Format + Len + 1;
  Value      = *(UINT32 *)Ptr;

  Print (L"%s", Value ? Format : Format_Alt);
}

STATIC CONST ACPI_PARSER  GICCFlagParser[] = {
  { L"Enabled",                      1,  0, L"%d",                              NULL,      NULL, NULL, NULL },
  { L"Performance Inter. Mode",      1,  1, L"Level Triggered\0Edge Triggered", DumpValue, NULL, NULL, NULL },
  { L"VGIC Maintenance Inter. Mode", 1,  2, L"Level Triggered\0Edge Triggered", DumpValue, NULL, NULL, NULL },
  { L"Online Capable",               1,  3, L"%d",                              NULL,      NULL, NULL, NULL },
  { L"Reserved",                     28, 4, L"%d",                              NULL,      NULL, NULL, NULL }
};

/**
  This function dumps the GICC Flags fields.
  Format string is unused.

  @param [in] Format Unused
  @param [in] Ptr    Pointer to the start of the buffer.
  @param [in] Length Length of the field.
**/
STATIC
VOID
EFIAPI
DumpGicCFlags (
  IN CONST CHAR16  *Format OPTIONAL,
  IN UINT8         *Ptr,
  IN UINT32        Length OPTIONAL
  )
{
  Print (L"0x%X\n", *(UINT32 *)Ptr);
  ParseAcpiBitFields (
    TRUE,
    2,
    NULL,
    Ptr,
    4,
    PARSER_PARAMS (GICCFlagParser)
    );
}

/**
  An ACPI_PARSER array describing the GICC Interrupt Controller Structure.
**/
STATIC CONST ACPI_PARSER  GicCParser[] = {
  { L"Type",                             1, 0,  L"0x%x",  NULL,          NULL, NULL, NULL },
  { L"Length",                           1, 1,  L"%d",    NULL,          NULL, NULL, NULL },
  { L"Reserved",                         2, 2,  L"0x%x",  NULL,          NULL, NULL, NULL },

  { L"CPU Interface Number",             4, 4,  L"0x%x",  NULL,          NULL, NULL, NULL },
  { L"ACPI Processor UID",               4, 8,  L"0x%x",  NULL,          NULL, NULL, NULL },
  { L"Flags",                            4, 12, NULL,     DumpGicCFlags, NULL, NULL, NULL },
  { L"Parking Protocol Version",         4, 16, L"0x%x",  NULL,          NULL, NULL, NULL },

  { L"Performance Interrupt GSIV",       4, 20, L"0x%x",  NULL,          NULL, NULL, NULL },
  { L"Parked Address",                   8, 24, L"0x%lx", NULL,          NULL, NULL, NULL },
  { L"Physical Base Address",            8, 32, L"0x%lx", NULL,          NULL, NULL, NULL },
  { L"GICV",                             8, 40, L"0x%lx", NULL,          NULL, NULL, NULL },
  { L"GICH",                             8, 48, L"0x%lx", NULL,          NULL, NULL, NULL },
  { L"VGIC Maintenance interrupt",       4, 56, L"0x%x",  NULL,          NULL, NULL, NULL },
  { L"GICR Base Address",                8, 60, L"0x%lx", NULL,          NULL, NULL, NULL },
  { L"MPIDR",                            8, 68, L"0x%lx", NULL,          NULL, NULL, NULL },
  { L"Processor Power Efficiency Class", 1, 76, L"0x%x",  NULL,          NULL, NULL, NULL },
  { L"Reserved",                         1, 77, L"0x%x",  NULL,          NULL, NULL, NULL },
  { L"SPE overflow Interrupt",           2, 78, L"0x%x",  NULL,          NULL,
    ValidateSpeOverflowInterrupt, NULL },
  { L"TRBE Interrupt",                   2, 80, L"0x%x",  NULL,          NULL,
    ValidateTrbeInterrupt, NULL },
  { L"IAFFID",                           2, 82, L"0x%x",  NULL,          NULL, NULL, NULL },
  { L"IrsID",                            4, 84, L"0x%x",  NULL,          NULL, NULL, NULL },
};

/**
  An ACPI_PARSER array describing the GICD Interrupt Controller Structure.
**/
STATIC CONST ACPI_PARSER  GicDParser[] = {
  { L"Type",                  1, 0,  L"0x%x",     NULL,       NULL, NULL, NULL },
  { L"Length",                1, 1,  L"%d",       NULL,       NULL, NULL, NULL },
  { L"Reserved",              2, 2,  L"0x%x",     NULL,       NULL, NULL, NULL },

  { L"GIC ID",                4, 4,  L"0x%x",     NULL,       NULL, NULL, NULL },
  { L"Physical Base Address", 8, 8,  L"0x%lx",    NULL,       NULL, NULL, NULL },
  { L"System Vector Base",    4, 16, L"0x%x",     NULL,       NULL,
    ValidateGICDSystemVectorBase, NULL },
  { L"GIC Version",           1, 20, L"%d",       NULL,       NULL, NULL, NULL },
  { L"Reserved",              3, 21, L"%x %x %x", Dump3Chars, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the MSI Frame Interrupt Controller Structure.
**/
STATIC CONST ACPI_PARSER  GicMSIFrameParser[] = {
  { L"Type",                  1, 0,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Length",                1, 1,  L"%d",    NULL, NULL, NULL, NULL },
  { L"Reserved",              2, 2,  L"0x%x",  NULL, NULL, NULL, NULL },

  { L"MSI Frame ID",          4, 4,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Physical Base Address", 8, 8,  L"0x%lx", NULL, NULL, NULL, NULL },
  { L"Flags",                 4, 16, L"0x%x",  NULL, NULL, NULL, NULL },

  { L"SPI Count",             2, 20, L"%d",    NULL, NULL, NULL, NULL },
  { L"SPI Base",              2, 22, L"0x%x",  NULL, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the GICR Interrupt Controller Structure.
**/
STATIC CONST ACPI_PARSER  GicRParser[] = {
  { L"Type",                         1, 0,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Length",                       1, 1,  L"%d",    NULL, NULL, NULL, NULL },
  { L"Reserved",                     2, 2,  L"0x%x",  NULL, NULL, NULL, NULL },

  { L"Discovery Range Base Address", 8, 4,  L"0x%lx", NULL, NULL, NULL,
    NULL },
  { L"Discovery Range Length",       4, 12, L"0x%x",  NULL, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the GIC ITS Interrupt Controller Structure.
**/
STATIC CONST ACPI_PARSER  GicITSParser[] = {
  { L"Type",                  1, 0,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Length",                1, 1,  L"%d",    NULL, NULL, NULL, NULL },
  { L"Reserved",              2, 2,  L"0x%x",  NULL, NULL, NULL, NULL },

  { L"GIC ITS ID",            4, 4,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Physical Base Address", 8, 8,  L"0x%lx", NULL, NULL, NULL, NULL },
  { L"Reserved",              4, 16, L"0x%x",  NULL, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the IO APIC Structure.
**/
STATIC CONST ACPI_PARSER  IoApic[] = {
  { L"Type",                         1, 0, L"0x%x", NULL, NULL, NULL, NULL },
  { L"Length",                       1, 1, L"%d",   NULL, NULL, NULL, NULL },
  { L"I/O APIC ID",                  1, 2, L"0x%x", NULL, NULL, NULL, NULL },
  { L"Reserved",                     1, 3, L"0x%x", NULL, NULL, NULL, NULL },
  { L"I/O APIC Address",             4, 4, L"0x%x", NULL, NULL, NULL, NULL },
  { L"Global System Interrupt Base", 4, 8, L"0x%x", NULL, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the Interrupt Source Override Structure.
**/
STATIC CONST ACPI_PARSER  InterruptSourceOverride[] = {
  { L"Type",                    1, 0, L"0x%x", NULL, NULL, NULL, NULL },
  { L"Length",                  1, 1, L"%d",   NULL, NULL, NULL, NULL },
  { L"Bus",                     1, 2, L"0x%x", NULL, NULL, NULL, NULL },
  { L"Source",                  1, 3, L"0x%x", NULL, NULL, NULL, NULL },
  { L"Global System Interrupt", 4, 4, L"0x%x", NULL, NULL, NULL, NULL },
  { L"Flags",                   2, 8, L"0x%x", NULL, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the Non-Maskable Interrupt (NMI) Source
  Structure.
**/
STATIC CONST ACPI_PARSER  NmiSource[] = {
  { L"Type",                    1, 0, L"0x%x", NULL, NULL, NULL, NULL },
  { L"Length",                  1, 1, L"%d",   NULL, NULL, NULL, NULL },
  { L"Flags",                   2, 2, L"0x%x", NULL, NULL, NULL, NULL },
  { L"Global System Interrupt", 4, 4, L"0x%x", NULL, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the Local APIC Address Override Structure.
**/
STATIC CONST ACPI_PARSER  LocalApicAddressOverride[] = {
  { L"Type",               1, 0, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Length",             1, 1, L"%d",    NULL, NULL, NULL, NULL },
  { L"Reserved",           2, 2, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Local APIC Address", 8, 4, L"0x%lx", NULL, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the I/O SAPIC Structure.
**/
STATIC CONST ACPI_PARSER  IoSapic[] = {
  { L"Type",                         1, 0, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Length",                       1, 1, L"%d",    NULL, NULL, NULL, NULL },
  { L"I/O APIC ID",                  1, 2, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Reserved",                     1, 3, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Global System Interrupt Base", 4, 4, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"I/O SAPIC Address",            8, 8, L"0x%lx", NULL, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the fixed part of the Processor Local
  SAPIC Structure. The ACPI Processor UID String that follows it is
  traced separately.
**/
STATIC CONST ACPI_PARSER  LocalSapic[] = {
  { L"Type",                     1, 0,  L"0x%x",     NULL,       NULL, NULL, NULL },
  { L"Length",                   1, 1,  L"%d",       NULL,       NULL, NULL, NULL },
  { L"ACPI Processor ID",        1, 2,  L"0x%x",     NULL,       NULL, NULL, NULL },
  { L"Local SAPIC ID",           1, 3,  L"0x%x",     NULL,       NULL, NULL, NULL },
  { L"Local SAPIC EID",          1, 4,  L"0x%x",     NULL,       NULL, NULL, NULL },
  { L"Reserved",                 3, 5,  L"0x%x%x%x", Dump3Chars, NULL, NULL, NULL },
  { L"Flags",                    4, 8,  L"0x%x",     NULL,       NULL, NULL, NULL },
  { L"ACPI Processor UID Value", 4, 12, L"0x%x",     NULL,       NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the Platform Interrupt Sources Structure.
**/
STATIC CONST ACPI_PARSER  PlatformInterruptSources[] = {
  { L"Type",                            1, 0,  L"0x%x", NULL, NULL, NULL, NULL },
  { L"Length",                          1, 1,  L"%d",   NULL, NULL, NULL, NULL },
  { L"Flags",                           2, 2,  L"0x%x", NULL, NULL, NULL, NULL },
  { L"Interrupt Type",                  1, 4,  L"0x%x", NULL, NULL, NULL, NULL },
  { L"Processor ID",                    1, 5,  L"0x%x", NULL, NULL, NULL, NULL },
  { L"Processor EID",                   1, 6,  L"0x%x", NULL, NULL, NULL, NULL },
  { L"I/O SAPIC Vector",                1, 7,  L"0x%x", NULL, NULL, NULL, NULL },
  { L"Global System Interrupt",         4, 8,  L"0x%x", NULL, NULL, NULL, NULL },
  { L"Platform Interrupt Source Flags", 4, 12, L"0x%x", NULL, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the Multiprocessor Wakeup Structure.
**/
STATIC CONST ACPI_PARSER  MultiprocessorWakeup[] = {
  { L"Type",            1, 0,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Length",          1, 1,  L"%d",    NULL, NULL, NULL, NULL },
  { L"Mailbox Version", 2, 2,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Reserved",        4, 4,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Mailbox Address", 8, 8,  L"0x%lx", NULL, NULL, NULL, NULL },
  { L"Reset Vector",    8, 16, L"0x%lx", NULL, NULL, NULL, NULL }
};

STATIC CONST ACPI_PARSER  LocalApicFlags[] = {
  { L"Enabled",        1,  0, L"%d", NULL, NULL, NULL, NULL },
  { L"Online Capable", 1,  1, L"%d", NULL, NULL, NULL, NULL },
  { L"Reserved",       30, 2, L"%d", NULL, NULL, NULL, NULL }
};

/**
  This function traces Bit Flags fields.
  If no format string is specified the Format must be NULL.

  @param [in] Format  Optional format string for tracing the data.
  @param [in] Ptr     Pointer to the start of the buffer.
  @param [in] Length  Length of the field.
**/
VOID
EFIAPI
DumpLocalApicBitFlags (
  IN CONST CHAR16  *Format OPTIONAL,
  IN UINT8         *Ptr,
  IN UINT32        Length
  )
{
  if (Format != NULL) {
    Print (Format, *(UINT32 *)Ptr);
    return;
  }

  Print (L"0x%X\n", *(UINT32 *)Ptr);
  ParseAcpiBitFields (
    TRUE,
    2,
    NULL,
    Ptr,
    4,
    PARSER_PARAMS (LocalApicFlags)
    );
}

/**
   An ACPI_PARSER array describing the Processor Local APIC Structure.
 **/
STATIC CONST ACPI_PARSER  ProcessorLocalApic[] = {
  { L"Type",               1, 0, L"0x%x", NULL,                  NULL, NULL, NULL },
  { L"Length",             1, 1, L"%d",   NULL,                  NULL, NULL, NULL },

  { L"ACPI Processor UID", 1, 2, L"0x%x", NULL,                  NULL, NULL, NULL },
  { L"APIC ID",            1, 3, L"0x%x", NULL,                  NULL, NULL, NULL },
  { L"Flags",              4, 4, NULL,    DumpLocalApicBitFlags, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the Processor Local x2APIC Structure.
**/
STATIC CONST ACPI_PARSER  ProcessorLocalX2Apic[] = {
  { L"Type",               1, 0,  L"0x%x", NULL,                  NULL, NULL, NULL },
  { L"Length",             1, 1,  L"%d",   NULL,                  NULL, NULL, NULL },
  { L"Reserved",           2, 2,  L"0x%x", NULL,                  NULL, NULL, NULL },

  { L"X2APIC ID",          4, 4,  L"0x%x", NULL,                  NULL, NULL, NULL },
  { L"Flags",              4, 8,  NULL,    DumpLocalApicBitFlags, NULL, NULL, NULL },
  { L"ACPI Processor UID", 4, 12, L"0x%x", NULL,                  NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the Local APIC NMI Structure.
**/
STATIC CONST ACPI_PARSER  LocalApicNmi[] = {
  { L"Type",               1, 0, L"0x%x", NULL, NULL, NULL, NULL },
  { L"Length",             1, 1, L"%d",   NULL, NULL, NULL, NULL },
  { L"ACPI Processor UID", 1, 2, L"0x%x", NULL, NULL, NULL, NULL },
  { L"Flags",              2, 3, L"0x%x", NULL, NULL, NULL, NULL },
  { L"Local APIC LINT#",   1, 5, L"0x%x", NULL, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the Local x2APIC NMI Structure.
**/
STATIC CONST ACPI_PARSER  LocalX2ApicNmi[] = {
  { L"Type",               1, 0, L"0x%x",     NULL,       NULL, NULL, NULL },
  { L"Length",             1, 1, L"%d",       NULL,       NULL, NULL, NULL },
  { L"Flags",              2, 2, L"0x%x",     NULL,       NULL, NULL, NULL },

  { L"ACPI Processor UID", 4, 4, L"0x%x",     NULL,       NULL, NULL, NULL },
  { L"Local x2APIC LINT#", 1, 8, L"0x%x",     NULL,       NULL, NULL, NULL },
  { L"Reserved",           3, 9, L"0x%x%x%x", Dump3Chars, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the Core Pragrammable Interrupt Controller (CORE PIC) Structure.
**/
STATIC CONST ACPI_PARSER  CorePic[] = {
  { L"Type",                  1, 0,  L"0x%x", NULL, NULL, NULL, NULL },
  { L"Length",                1, 1,  L"%d",   NULL, NULL, NULL, NULL },
  { L"Version",               1, 2,  L"0x%x", NULL, NULL, NULL, NULL },
  { L"ACPI Processor ID",     4, 3,  L"0x%x", NULL, NULL, NULL, NULL },
  { L"Physical Processor ID", 4, 7,  L"0x%x", NULL, NULL, NULL, NULL },
  { L"Flags",                 4, 11, L"0x%x", NULL, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the Leagcy I/O Programmable Interrupt Controller (LIO PIC) Structure.
**/
STATIC CONST ACPI_PARSER  LegacyIoPic[] = {
  { L"Type",                   1, 0,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Length",                 1, 1,  L"%d",    NULL, NULL, NULL, NULL },
  { L"Version",                1, 2,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Base Address",           8, 3,  L"0x%lx", NULL, NULL, NULL, NULL },
  { L"Size",                   2, 11, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Cascade Vector",         2, 13, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Cascade vector mapping", 8, 15, L"0x%lx", NULL, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the HyperTransport Programmable Interrupt Controller (HT PIC) Structure.
**/
STATIC CONST ACPI_PARSER  HyperTransportPic[] = {
  { L"Type",           1, 0,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Length",         1, 1,  L"%d",    NULL, NULL, NULL, NULL },
  { L"Version",        1, 2,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Base Address",   8, 3,  L"0x%lx", NULL, NULL, NULL, NULL },
  { L"Size",           2, 11, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Cascade Vector", 8, 13, L"0x%lx", NULL, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the Extend I/0 Programmable Interrupt Controller (EIO PIC) Structure.
**/
STATIC CONST ACPI_PARSER  ExtendIoPic[] = {
  { L"Type",           1, 0, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Length",         1, 1, L"%d",    NULL, NULL, NULL, NULL },
  { L"Version",        1, 2, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Cascade Vector", 1, 3, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Node",           1, 4, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Node Map",       8, 5, L"0x%lx", NULL, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the MSI Programmable Interrupt Controller (MSI PIC) Structure.
**/
STATIC CONST ACPI_PARSER  MsiPic[] = {
  { L"Type",            1, 0,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Length",          1, 1,  L"%d",    NULL, NULL, NULL, NULL },
  { L"Version",         1, 2,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Message Address", 8, 3,  L"0x%lx", NULL, NULL, NULL, NULL },
  { L"Start",           4, 11, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Count",           4, 15, L"0x%x",  NULL, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the Bridge I/O Programmable Interrupt Controller (BIO PIC) Structure.
**/
STATIC CONST ACPI_PARSER  BridgeIoPic[] = {
  { L"Type",         1, 0,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Length",       1, 1,  L"%d",    NULL, NULL, NULL, NULL },
  { L"Version",      1, 2,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Base Address", 8, 3,  L"0x%lx", NULL, NULL, NULL, NULL },
  { L"Size",         2, 11, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Hardware ID",  2, 13, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"GSI base",     2, 15, L"0x%x",  NULL, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the LPC Programmable Interrupt Controller (LPC PIC) Structure.
**/
STATIC CONST ACPI_PARSER  LpcPic[] = {
  { L"Type",           1, 0,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Length",         1, 1,  L"%d",    NULL, NULL, NULL, NULL },
  { L"Version",        1, 2,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Base Address",   8, 3,  L"0x%lx", NULL, NULL, NULL, NULL },
  { L"Size",           2, 11, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Cascade vector", 2, 13, L"0x%x",  NULL, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the RISC-V Interrupt Controller (RINTC)
  Structure.
**/
STATIC CONST ACPI_PARSER  Rintc[] = {
  { L"Type",                             1, 0,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Length",                           1, 1,  L"%d",    NULL, NULL, NULL, NULL },
  { L"Version",                          1, 2,  L"%d",    NULL, NULL, NULL, NULL },
  { L"Reserved",                         1, 3,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Flags",                            4, 4,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Hart ID",                          8, 8,  L"0x%lx", NULL, NULL, NULL, NULL },
  { L"ACPI Processor UID",               4, 16, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"External Interrupt Controller ID", 4, 20, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"IMSIC Base Address",               8, 24, L"0x%lx", NULL, NULL, NULL, NULL },
  { L"IMSIC Size",                       4, 32, L"0x%x",  NULL, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the RISC-V Incoming MSI Controller (IMSIC)
  Structure.
**/
STATIC CONST ACPI_PARSER  Imsic[] = {
  { L"Type",                1, 0,  L"0x%x", NULL, NULL, NULL, NULL },
  { L"Length",              1, 1,  L"%d",   NULL, NULL, NULL, NULL },
  { L"Version",             1, 2,  L"%d",   NULL, NULL, NULL, NULL },
  { L"Reserved",            1, 3,  L"0x%x", NULL, NULL, NULL, NULL },
  { L"Flags",               4, 4,  L"0x%x", NULL, NULL, NULL, NULL },
  { L"Number of IDs",       2, 8,  L"%d",   NULL, NULL, NULL, NULL },
  { L"Number of Guest IDs", 2, 10, L"%d",   NULL, NULL, NULL, NULL },
  { L"Guest Index Bits",    1, 12, L"%d",   NULL, NULL, NULL, NULL },
  { L"Hart Index Bits",     1, 13, L"%d",   NULL, NULL, NULL, NULL },
  { L"Group Index Bits",    1, 14, L"%d",   NULL, NULL, NULL, NULL },
  { L"Group Index Shift",   1, 15, L"%d",   NULL, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the RISC-V Advanced Platform Level
  Interrupt Controller (APLIC) Structure.
**/
STATIC CONST ACPI_PARSER  Aplic[] = {
  { L"Type",                             1, 0,  L"0x%x",  NULL,       NULL, NULL, NULL },
  { L"Length",                           1, 1,  L"%d",    NULL,       NULL, NULL, NULL },
  { L"Version",                          1, 2,  L"%d",    NULL,       NULL, NULL, NULL },
  { L"APLIC ID",                         1, 3,  L"0x%x",  NULL,       NULL, NULL, NULL },
  { L"Flags",                            4, 4,  L"0x%x",  NULL,       NULL, NULL, NULL },
  { L"Hardware ID",                      8, 8,  NULL,     Dump8Chars, NULL, NULL, NULL },
  { L"Number of IDCs",                   2, 16, L"%d",    NULL,       NULL, NULL, NULL },
  { L"Total External Interrupt Sources", 2, 18, L"%d",    NULL,       NULL, NULL, NULL },
  { L"Global System Interrupt Base",     4, 20, L"0x%x",  NULL,       NULL, NULL, NULL },
  { L"APLIC Address",                    8, 24, L"0x%lx", NULL,       NULL, NULL, NULL },
  { L"APLIC Size",                       4, 32, L"0x%x",  NULL,       NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the RISC-V Platform Level Interrupt
  Controller (PLIC) Structure.
**/
STATIC CONST ACPI_PARSER  Plic[] = {
  { L"Type",                             1, 0,  L"0x%x",  NULL,       NULL, NULL, NULL },
  { L"Length",                           1, 1,  L"%d",    NULL,       NULL, NULL, NULL },
  { L"Version",                          1, 2,  L"%d",    NULL,       NULL, NULL, NULL },
  { L"PLIC ID",                          1, 3,  L"0x%x",  NULL,       NULL, NULL, NULL },
  { L"Hardware ID",                      8, 4,  NULL,     Dump8Chars, NULL, NULL, NULL },
  { L"Total External Interrupt Sources", 2, 12, L"%d",    NULL,       NULL, NULL, NULL },
  { L"Max Priority",                     2, 14, L"%d",    NULL,       NULL, NULL, NULL },
  { L"Flags",                            4, 16, L"0x%x",  NULL,       NULL, NULL, NULL },
  { L"PLIC Size",                        4, 20, L"0x%x",  NULL,       NULL, NULL, NULL },
  { L"PLIC Address",                     8, 24, L"0x%lx", NULL,       NULL, NULL, NULL },
  { L"Global System Interrupt Base",     4, 32, L"0x%x",  NULL,       NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the GIC IRS Interrupt Controller Structure.
**/
STATIC CONST ACPI_PARSER  GicIrsParser[] = {
  { L"Type",                   1, 0,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Length",                 1, 1,  L"%d",    NULL, NULL, NULL, NULL },
  { L"GIC Version",            1, 2,  L"%d",    NULL, NULL, NULL, NULL },
  { L"Reserved",               1, 3,  L"0x%x",  NULL, NULL, NULL, NULL },

  { L"GIC IRS ID",             4, 4,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Flags",                  4, 8,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Reserved",               4, 12, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"IRS Config Frame Base",  8, 16, L"0x%lx", NULL, NULL, NULL, NULL },
  { L"IRS Set LPI Frame Base", 8, 24, L"0x%lx", NULL, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the GIC ITSv5 Interrupt Controller Structure.
**/
STATIC CONST ACPI_PARSER  GicItsV5Parser[] = {
  { L"Type",                  1, 0, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Length",                1, 1, L"%d",    NULL, NULL, NULL, NULL },
  { L"Flags",                 1, 2, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Reserved",              1, 3, L"0x%x",  NULL, NULL, NULL, NULL },

  { L"GIC ITS ID",            4, 4, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Physical Base Address", 8, 8, L"0x%lx", NULL, NULL, NULL, NULL },
};

/**
  An ACPI_PARSER array describing the GIC ITSv5 Translate Frame Structure.
**/
STATIC CONST ACPI_PARSER  GicItsV5TranslateFrameParser[] = {
  { L"Type",                             1, 0,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Length",                           1, 1,  L"%d",    NULL, NULL, NULL, NULL },
  { L"Reserved",                         2, 2,  L"0x%x",  NULL, NULL, NULL, NULL },

  { L"Linked GIC ITS ID",                4, 4,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"ITS Translate Frame ID",           4, 8,  L"0x%x",  NULL, NULL, NULL, NULL },
  { L"Reserved",                         4, 12, L"0x%x",  NULL, NULL, NULL, NULL },
  { L"ITS Translate Frame Base Address", 8, 16, L"0x%lx", NULL, NULL, NULL, NULL }
};

/**
  An ACPI_PARSER array describing the ACPI MADT Table.
**/
STATIC CONST ACPI_PARSER  MadtParser[] = {
  PARSE_ACPI_HEADER (&AcpiHdrInfo),
  { L"Local Interrupt Controller Address",4,         36, L"0x%x", NULL, NULL, NULL,
    NULL },
  { L"Flags",                      4,         40, L"0x%x", NULL, NULL, NULL,NULL}
};

/**
  An ACPI_PARSER array describing the MADT Interrupt Controller Structure Header Structure.
**/
STATIC CONST ACPI_PARSER  MadtInterruptControllerHeaderParser[] = {
  { NULL,        1, 0, NULL, NULL, (VOID **)&MadtInterruptControllerType,   NULL, NULL },
  { L"Length",   1, 1, NULL, NULL, (VOID **)&MadtInterruptControllerLength, NULL,
    NULL },
  { L"Reserved", 2, 2, NULL, NULL, NULL,                                    NULL, NULL }
};

/**
  This function traces the ACPI Processor UID String of a Processor Local
  SAPIC Structure. The string is null-terminated and starts right after the
  fixed part of the structure.

  @param [in] Ptr                Pointer to the start of the Local SAPIC
                                 Structure.
  @param [in] Length             Length of the Local SAPIC Structure.
  @param [in] AcpiTableRevision  Revision of the MADT.
**/
STATIC
VOID
DumpLocalSapicUidString (
  IN CONST UINT8  *Ptr,
  IN UINT32       Length,
  IN UINT8        AcpiTableRevision
  )
{
  UINT32  Offset;

  Offset = sizeof (EFI_ACPI_6_3_PROCESSOR_LOCAL_SAPIC_STRUCTURE);
  if (Length < Offset) {
    // The ACPI Processor UID fields were added in ACPI 3.0.
    if (GetConsistencyChecking () &&
        (AcpiTableRevision >= EFI_ACPI_3_0_MULTIPLE_APIC_DESCRIPTION_TABLE_REVISION))
    {
      IncrementErrorCount ();
      Print (L"ERROR: ACPI Processor UID fields are missing.\n");
    }

    return;
  }

  PrintFieldName (4, L"ACPI Processor UID String");
  while ((Offset < Length) && (Ptr[Offset] != '\0')) {
    Print (L"%c", Ptr[Offset]);
    Offset++;
  }

  Print (L"\n");

  if (GetConsistencyChecking () && (Offset >= Length)) {
    IncrementErrorCount ();
    Print (L"ERROR: ACPI Processor UID String is not null-terminated.\n");
  }
}

/**
  This function returns the minimum length of an Interrupt Controller
  Structure, so that all of its mandatory fields are present.

  @param [in] Ptr     Pointer to the start of the Interrupt Controller
                      Structure.
  @param [in] Length  Length of the Interrupt Controller Structure.

  @return The minimum length, or 0 if no minimum length is checked for
          this structure type.
**/
STATIC
UINT32
GetMadtStructureMinimumLength (
  IN CONST UINT8  *Ptr,
  IN UINT32       Length
  )
{
  switch (Ptr[0]) {
    // Use the structure from the ACPI version that first defines the type,
    // so that structures following an older layout are still accepted.
    case EFI_ACPI_6_3_NON_MASKABLE_INTERRUPT_SOURCE:
      return sizeof (EFI_ACPI_1_0_NON_MASKABLE_INTERRUPT_SOURCE_STRUCTURE);
    case EFI_ACPI_6_3_LOCAL_APIC_NMI:
      return sizeof (EFI_ACPI_1_0_LOCAL_APIC_NMI_STRUCTURE);
    case EFI_ACPI_6_3_LOCAL_APIC_ADDRESS_OVERRIDE:
      return sizeof (EFI_ACPI_2_0_LOCAL_APIC_ADDRESS_OVERRIDE_STRUCTURE);
    case EFI_ACPI_6_3_IO_SAPIC:
      return sizeof (EFI_ACPI_2_0_IO_SAPIC_STRUCTURE);
    case EFI_ACPI_6_3_LOCAL_SAPIC:
      return sizeof (EFI_ACPI_2_0_PROCESSOR_LOCAL_SAPIC_STRUCTURE);
    case EFI_ACPI_6_3_PLATFORM_INTERRUPT_SOURCES:
      return sizeof (EFI_ACPI_2_0_PLATFORM_INTERRUPT_SOURCES_STRUCTURE);
    case EFI_ACPI_6_4_MULTIPROCESSOR_WAKEUP:
      // Mailbox Version 0 structures have no Reset Vector field.
      if ((Length < sizeof (EFI_ACPI_6_4_MULTIPROCESSOR_WAKEUP_STRUCTURE)) ||
          (ReadUnaligned16 ((CONST UINT16 *)(Ptr + 2)) == 0))
      {
        return sizeof (EFI_ACPI_6_4_MULTIPROCESSOR_WAKEUP_STRUCTURE);
      }

      return sizeof (EFI_ACPI_6_6_MULTIPROCESSOR_WAKEUP_STRUCTURE);
    case EFI_ACPI_6_6_RINTC:
      return sizeof (EFI_ACPI_6_6_RINTC_STRUCTURE);
    case EFI_ACPI_6_6_IMSIC:
      return sizeof (EFI_ACPI_6_6_IMSIC_STRUCTURE);
    case EFI_ACPI_6_6_APLIC:
      return sizeof (EFI_ACPI_6_6_APLIC_STRUCTURE);
    case EFI_ACPI_6_6_PLIC:
      return sizeof (EFI_ACPI_6_6_PLIC_STRUCTURE);
    default:
      return 0;
  }
}

/**
  This function parses the ACPI MADT table.
  When trace is enabled this function parses the MADT table and
  traces the ACPI table fields.

  This function currently parses the following Interrupt Controller
  Structures:
    - GICC
    - GICD
    - GIC MSI Frame
    - GICR
    - GIC ITS
    - GIC IRS
    - GIC ITSv5
    - GIC ITSv5 translate frame

  This function also performs validation of the ACPI table fields.

  @param [in] Trace              If TRUE, trace the ACPI fields.
  @param [in] Ptr                Pointer to the start of the buffer.
  @param [in] AcpiTableLength    Length of the ACPI table.
  @param [in] AcpiTableRevision  Revision of the ACPI table.
**/
VOID
EFIAPI
ParseAcpiMadt (
  IN BOOLEAN  Trace,
  IN UINT8    *Ptr,
  IN UINT32   AcpiTableLength,
  IN UINT8    AcpiTableRevision
  )
{
  UINT32  Offset;
  UINT8   *InterruptContollerPtr;
  UINT32  GICDCount;
  UINT32  MinimumLength;

  GICDCount = 0;

  if (!Trace) {
    return;
  }

  Offset = ParseAcpi (
             TRUE,
             0,
             "MADT",
             Ptr,
             AcpiTableLength,
             PARSER_PARAMS (MadtParser)
             );
  InterruptContollerPtr = Ptr + Offset;

  while (Offset < AcpiTableLength) {
    // Parse Interrupt Controller Structure to obtain Length.
    ParseAcpi (
      FALSE,
      0,
      NULL,
      InterruptContollerPtr,
      AcpiTableLength - Offset,
      PARSER_PARAMS (MadtInterruptControllerHeaderParser)
      );

    // Check if the values used to control the parsing logic have been
    // successfully read.
    if ((MadtInterruptControllerType == NULL) ||
        (MadtInterruptControllerLength == NULL))
    {
      IncrementErrorCount ();
      Print (
        L"ERROR: Insufficient remaining table buffer length to read the " \
        L"Interrupt Controller Structure header. Length = %d.\n",
        AcpiTableLength - Offset
        );
      return;
    }

    // Validate Interrupt Controller Structure length
    if ((*MadtInterruptControllerLength == 0) ||
        ((Offset + (*MadtInterruptControllerLength)) > AcpiTableLength))
    {
      IncrementErrorCount ();
      Print (
        L"ERROR: Invalid Interrupt Controller Structure length. " \
        L"Length = %d. Offset = %d. AcpiTableLength = %d.\n",
        *MadtInterruptControllerLength,
        Offset,
        AcpiTableLength
        );
      return;
    }

    MinimumLength = GetMadtStructureMinimumLength (
                      InterruptContollerPtr,
                      *MadtInterruptControllerLength
                      );
    if (*MadtInterruptControllerLength < MinimumLength) {
      IncrementErrorCount ();
      Print (
        L"ERROR: Interrupt Controller Structure is too short. " \
        L"Type = 0x%x. Length = %d. Minimum Length = %d.\n",
        *MadtInterruptControllerType,
        *MadtInterruptControllerLength,
        MinimumLength
        );
    }

    switch (*MadtInterruptControllerType) {
      case EFI_ACPI_6_3_GIC:
      {
        ParseAcpi (
          TRUE,
          2,
          "GICC",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (GicCParser)
          );
        break;
      }

      case EFI_ACPI_6_3_GICD:
      {
        if (++GICDCount > 1) {
          IncrementErrorCount ();
          Print (
            L"ERROR: Only one GICD must be present,"
            L" GICDCount = %d\n",
            GICDCount
            );
        }

        ParseAcpi (
          TRUE,
          2,
          "GICD",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (GicDParser)
          );
        break;
      }

      case EFI_ACPI_6_3_GIC_MSI_FRAME:
      {
        ParseAcpi (
          TRUE,
          2,
          "GIC MSI Frame",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (GicMSIFrameParser)
          );
        break;
      }

      case EFI_ACPI_6_3_GICR:
      {
        ParseAcpi (
          TRUE,
          2,
          "GICR",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (GicRParser)
          );
        break;
      }

      case EFI_ACPI_6_3_GIC_ITS:
      {
        ParseAcpi (
          TRUE,
          2,
          "GIC ITS",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (GicITSParser)
          );
        break;
      }

      case EFI_ACPI_6_3_IO_APIC:
      {
        ParseAcpi (
          TRUE,
          2,
          "IO APIC",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (IoApic)
          );
        break;
      }

      case EFI_ACPI_6_3_INTERRUPT_SOURCE_OVERRIDE:
      {
        ParseAcpi (
          TRUE,
          2,
          "INTERRUPT SOURCE OVERRIDE",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (InterruptSourceOverride)
          );
        break;
      }

      case EFI_ACPI_6_3_NON_MASKABLE_INTERRUPT_SOURCE:
      {
        ParseAcpi (
          TRUE,
          2,
          "NMI SOURCE",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (NmiSource)
          );
        break;
      }

      case EFI_ACPI_6_3_PROCESSOR_LOCAL_APIC:
      {
        ParseAcpi (
          TRUE,
          2,
          "PROCESSOR LOCAL APIC",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (ProcessorLocalApic)
          );
        break;
      }

      case EFI_ACPI_6_3_LOCAL_APIC_NMI:
      {
        ParseAcpi (
          TRUE,
          2,
          "LOCAL APIC NMI",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (LocalApicNmi)
          );
        break;
      }

      case EFI_ACPI_6_3_LOCAL_APIC_ADDRESS_OVERRIDE:
      {
        ParseAcpi (
          TRUE,
          2,
          "LOCAL APIC ADDRESS OVERRIDE",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (LocalApicAddressOverride)
          );
        break;
      }

      case EFI_ACPI_6_3_IO_SAPIC:
      {
        ParseAcpi (
          TRUE,
          2,
          "IO SAPIC",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (IoSapic)
          );
        break;
      }

      case EFI_ACPI_6_3_LOCAL_SAPIC:
      {
        ParseAcpi (
          TRUE,
          2,
          "PROCESSOR LOCAL SAPIC",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (LocalSapic)
          );
        DumpLocalSapicUidString (
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          AcpiTableRevision
          );
        break;
      }

      case EFI_ACPI_6_3_PLATFORM_INTERRUPT_SOURCES:
      {
        ParseAcpi (
          TRUE,
          2,
          "PLATFORM INTERRUPT SOURCES",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (PlatformInterruptSources)
          );
        break;
      }

      case EFI_ACPI_6_3_PROCESSOR_LOCAL_X2APIC:
      {
        ParseAcpi (
          TRUE,
          2,
          "PROCESSOR LOCAL X2APIC",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (ProcessorLocalX2Apic)
          );
        break;
      }

      case EFI_ACPI_6_3_LOCAL_X2APIC_NMI:
      {
        ParseAcpi (
          TRUE,
          2,
          "LOCAL x2APIC NMI",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (LocalX2ApicNmi)
          );
        break;
      }

      case EFI_ACPI_6_4_MULTIPROCESSOR_WAKEUP:
      {
        ParseAcpi (
          TRUE,
          2,
          "MULTIPROCESSOR WAKEUP",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (MultiprocessorWakeup)
          );
        break;
      }

      case EFI_ACPI_6_5_CORE_PIC:
      {
        ParseAcpi (
          TRUE,
          2,
          "CORE PIC",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (CorePic)
          );
        break;
      }

      case EFI_ACPI_6_5_LIO_PIC:
      {
        ParseAcpi (
          TRUE,
          2,
          "LIO PIC",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (LegacyIoPic)
          );
        break;
      }

      case EFI_ACPI_6_5_HT_PIC:
      {
        ParseAcpi (
          TRUE,
          2,
          "HT PIC",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (HyperTransportPic)
          );
        break;
      }

      case EFI_ACPI_6_5_EIO_PIC:
      {
        ParseAcpi (
          TRUE,
          2,
          "EIO PIC",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (ExtendIoPic)
          );
        break;
      }

      case EFI_ACPI_6_5_MSI_PIC:
      {
        ParseAcpi (
          TRUE,
          2,
          "MSI PIC",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (MsiPic)
          );
        break;
      }

      case EFI_ACPI_6_5_BIO_PIC:
      {
        ParseAcpi (
          TRUE,
          2,
          "BIO PIC",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (BridgeIoPic)
          );
        break;
      }

      case EFI_ACPI_6_5_LPC_PIC:
      {
        ParseAcpi (
          TRUE,
          2,
          "LPC PIC",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (LpcPic)
          );
        break;
      }

      case EFI_ACPI_6_6_RINTC:
      {
        ParseAcpi (
          TRUE,
          2,
          "RINTC",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (Rintc)
          );
        break;
      }

      case EFI_ACPI_6_6_IMSIC:
      {
        ParseAcpi (
          TRUE,
          2,
          "IMSIC",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (Imsic)
          );
        break;
      }

      case EFI_ACPI_6_6_APLIC:
      {
        ParseAcpi (
          TRUE,
          2,
          "APLIC",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (Aplic)
          );
        break;
      }

      case EFI_ACPI_6_6_PLIC:
      {
        ParseAcpi (
          TRUE,
          2,
          "PLIC",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (Plic)
          );
        break;
      }

      case EFI_ACPI_6_7_GIC_IRS:
      {
        ParseAcpi (
          TRUE,
          2,
          "GIC IRS",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (GicIrsParser)
          );
        break;
      }

      case EFI_ACPI_6_7_GIC_ITSV5:
      {
        ParseAcpi (
          TRUE,
          2,
          "GIC ITSv5",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (GicItsV5Parser)
          );
        break;
      }

      case EFI_ACPI_6_7_GIC_ITSV5_TRANSLATE_FRAME:
      {
        ParseAcpi (
          TRUE,
          2,
          "GIC ITSv5 Translate Frame",
          InterruptContollerPtr,
          *MadtInterruptControllerLength,
          PARSER_PARAMS (GicItsV5TranslateFrameParser)
          );
        break;
      }

      default:
      {
        IncrementErrorCount ();
        Print (
          L"ERROR: Unknown Interrupt Controller Structure,"
          L" Type = %d, Length = %d\n",
          *MadtInterruptControllerType,
          *MadtInterruptControllerLength
          );
      }
    } // switch

    InterruptContollerPtr += *MadtInterruptControllerLength;
    Offset                += *MadtInterruptControllerLength;
  } // while
}
