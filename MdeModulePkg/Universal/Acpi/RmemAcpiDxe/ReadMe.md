# Reserved-Memory Reporting through ACPI

## Summary

Reserved-Memory Reporting (RMEM) describes authoritative firmware-reserved
physical-memory ranges through an ACPI table. It provides reservation sizes,
purpose categories, and diagnostic labels without changing memory
ownership or access permissions.

This document describes the EDK II producer interfaces, validation rules,
publication policy, and platform integration for RMEM.

## Status

Reserved-Memory Reporting (RMEM) Revision 1 is the Microsoft-recommended
firmware interface for silicon partners and OEMs to report reserved
physical-memory ranges on Windows devices. The format has been approved by
the ACPI Working Group and is published in the
[Microsoft RMEM documentation](https://learn.microsoft.com/en-us/windows-hardware/drivers/bringup/acpi-reserved-memory-reporting-table).
The UEFI Forum lists `RMEM` on its
[Links to ACPI-related Documents](https://uefi.org/acpi) page.

The Microsoft RMEM document is the authoritative format reference; the HOB and
registration protocol are firmware implementation interfaces, not additions
to the PI specification.

## Motivation

Firmware can reserve physical memory for security services, device operation,
firmware runtime use, shared memory, crash handling, and other platform
functions. Operating systems generally report an aggregate hardware-reserved
amount without explaining the purpose of each range.

RMEM helps:

- Explain differences between installed and operating-system-visible memory.
- Diagnose unexpectedly large reservations.
- Compare firmware configurations across systems.
- Attribute reservations without a vendor-specific kernel-mode or user-mode
  driver.

## Goals

- Report the base address, size, purpose category, and diagnostic label for
  each authoritative reserved-memory range.
- Keep platform-specific discovery separate from common table construction.
- Support reservations known before DXE and reservations finalized during DXE.
- Publish one versioned, checksummed ACPI table.
- Avoid changing the system memory map or granting access to reported ranges.

## Non-Goals

- Defining ownership, access permissions, or security policy for a range.
- Replacing the UEFI memory map, ACPI resource descriptions, or existing
  architecture-specific reservation mechanisms.
- Allowing an operating system or application to access reported memory.
- Reporting device MMIO, uninstalled address space, alignment holes, or
  ordinary usable memory.
- Standardizing platform-specific discovery mechanisms.

## Architecture

Range discovery remains with platform and silicon modules. The common RMEM DXE
publisher owns validation, conflict handling, serialization, and ACPI table
installation.

```mermaid
flowchart LR
  PreDxeProducer["Pre-DXE Platform or Silicon Producer"]
  DxeProducer["DXE Platform or Silicon Producer"]
  Hob[("RMEM Record GUID HOBs")]

  subgraph CommonDriver["Common RMEM DXE Driver"]
    Publisher["RMEM ACPI Publisher"]
  end

  Table[("RMEM ACPI Table")]
  Consumer["Operating-System Diagnostic Consumer"]

  PreDxeProducer -->|"BuildGuidDataHob()"| Hob
  Publisher -->|"GetFirstGuidHob() / GetNextGuidHob()"| Hob
  Hob -->|"RMEM_HOB_RECORD data"| Publisher
  DxeProducer -->|"AddReservedRange()"| Publisher
  Publisher -->|"InstallAcpiTable()"| Table
  Table --> Consumer

  classDef rmem fill:#1e3a5f,stroke:#0f172a,color:#fff
  class Hob,Publisher,Table rmem
  style CommonDriver fill:#1e3a5f,stroke:#0f172a,stroke-width:3px,color:#fff
```

A platform may use the pre-DXE path, the DXE path, or both. Each reservation
should have one owning producer and one transport path.

### Pre-DXE Producers

A producer creates one `RMEM_HOB_RECORD` GUID HOB for each memory reservation
known before DXE that will remain reserved during runtime. The producer must
use an authoritative reservation source. A gap in the UEFI memory map is not
sufficient evidence that a range is reserved DRAM.

The HOB record is defined in
`MdeModulePkg/Include/Guid/ReservedMemoryReportingHob.h`.

### DXE Producers

A DXE producer locates `EDKII_RMEM_REGISTRATION_PROTOCOL` and calls
`AddReservedRange()` for a reservation allocated, discovered, or finalized
during DXE. The publisher copies the label before returning.

The registration protocol is defined in
`MdeModulePkg/Include/Protocol/ReservedMemoryReporting.h`.

To register directly from a DXE driver's entry point:

1. Include `<Protocol/ReservedMemoryReporting.h>` and list
   `UefiBootServicesTableLib` in the producer's INF `[LibraryClasses]` section
   to access `gBS`.
2. List `MdeModulePkg/MdeModulePkg.dec` in the producer's INF `[Packages]`
   section and `gEdkiiRmemRegistrationProtocolGuid` in `[Protocols]`.
   Include that protocol GUID in the producer's `[Depex]` expression so it
   dispatches after the registration protocol is installed.
3. Use `gBS->LocateProtocol()` with `gEdkiiRmemRegistrationProtocolGuid` to
   obtain an `EDKII_RMEM_REGISTRATION_PROTOCOL` instance.
4. Call its `AddReservedRange()` function with the protocol instance, actual
   physical base address, size in bytes, category, flags, and a nonempty label.
   The base and size must be 4-KiB aligned, including for address-hidden ranges.
5. Check the returned status. `EFI_INVALID_PARAMETER` indicates invalid input;
   `EFI_BAD_BUFFER_SIZE` indicates an oversized label; `EFI_ACCESS_DENIED`
   indicates an overlap or finalized registration; and `EFI_OUT_OF_RESOURCES`
   indicates that registration capacity has been reached.

Complete registration before `ReadyToBoot`. Do not defer registration to a
`ReadyToBoot` callback, because the publisher may already have frozen the
entry set. The producer does not install the ACPI table itself.

Call the registration protocol at `TPL_NOTIFY` or lower. Registration and
finalization protect the shared entry state at `TPL_NOTIFY`; ACPI table
allocation and installation run after the original TPL is restored.

### Common Publisher

`RmemAcpiDxe` performs the following operations:

1. Imports and validates all RMEM GUID HOB instances.
2. Installs the DXE registration protocol.
3. Accepts registrations until `ReadyToBoot`.
4. Applies the same validation and conflict policy to both producer paths.
5. Freezes the entry set at `ReadyToBoot`.
6. Constructs, checksums, and installs one RMEM ACPI table.

## Revision 1 Table Layout

The Revision 1 table contains a standard 36-byte ACPI description header, a
2-byte entry count, a 2-byte entry offset, and zero or more packed 48-byte
entries.

```text
+----------------------+------------+-------------+----------+----------+----------+---------+----------+
| ACPI header          | EntryCount | EntryOffset | Base     | Size     | Category | Flags   | Label    |
| 36 bytes             | 2 bytes    | 2 bytes     | 8 bytes  | 8 bytes  | 2 bytes  | 2 bytes | 28 bytes |
+----------------------+------------+-------------+----------+----------+----------+---------+----------+
|<----------- table header: 40 bytes ----------->|<------------ each entry: 48 bytes ------------>|
```

For Revision 1, `EntryOffset` is 40 and the total table length is
`EntryOffset + (48 * EntryCount)` bytes.
The entry array therefore begins at an 8-byte-aligned offset from the table
base.

| Table offset | Size | Field | Description |
| ---: | ---: | --- | --- |
| 0 | 36 | `Header` | Standard ACPI description header |
| 36 | 2 | `EntryCount` | Number of entries following the header |
| 38 | 2 | `EntryOffset` | Byte offset from the table start to the first entry |
| 40 | `48 * EntryCount` | `Entries` | Packed array of RMEM entries |

Each entry has the following layout:

| Entry offset | Size | Field | Description |
| ---: | ---: | --- | --- |
| 0 | 8 | `Base` | First physical byte of the reserved range |
| 8 | 8 | `Size` | Range length in bytes |
| 16 | 2 | `Category` | Numeric purpose category |
| 18 | 2 | `Flags` | Entry attributes |
| 20 | 28 | `Label` | Null-terminated, zero-padded ASCII label |

The authoritative structure definitions are in
`MdeModulePkg/Include/Guid/ReservedMemoryReportingTable.h`.

## Categories

Revision 1 defines the following wire values:

| Value | Category | Intended use |
| ---: | --- | --- |
| 0 | Unknown | Invalid sentinel for missing or uninitialized values |
| 1 | Security | Isolated execution, security processors, or protected services |
| 2 | SharedMemory | Memory shared across firmware execution environments |
| 3 | DisplayFramebuffer | Pre-OS or persistent display framebuffer memory |
| 4 | GpuReserved | Memory reserved for graphics use |
| 5 | AiAcceleratorReserved | Memory reserved for AI acceleration |
| 6 | FirmwareRuntime | Runtime data, services, or crash diagnostics |
| 7 | Other | A reservation that does not fit another category |

`RmemCategoryMax` is an exclusive implementation bound and is not a valid wire
value. Producers must provide a category greater than `RmemCategoryUnknown` and
less than `RmemCategoryMax`.

## Flags

Revision 1 defines `RMEM_ENTRY_FLAG_ADDRESS_HIDDEN` in bit 0. When this flag is
clear, `Base` contains the first physical byte of the range. When this flag is
set, the serialized `Base` field must be zero and consumers must treat the
address as intentionally redacted.

Producers must provide the actual base address to the GUID HOB or registration
protocol even when the address is hidden. The publisher uses the actual address
for range and overlap validation and redacts it only when constructing the ACPI
table. All undefined flag bits must be zero.

## Validation and Conflict Policy

The publisher currently:

- Logs, asserts in debug builds, and skips HOBs with an unexpected payload
  size or invalid entry.
- Requires base addresses and sizes to be aligned to 4 KiB.
- Rejects zero-sized ranges, physical-address arithmetic overflow, and ranges
  beyond the address width reported by the CPU HOB.
- Does not start if the CPU HOB is missing or reports an invalid physical
  address width.
- Rejects unknown, maximum, and out-of-range categories.
- Rejects undefined flag bits.
- Rejects labels that are not null-terminated within the fixed label field.
- Requires a nonempty diagnostic label containing only printable ASCII
  characters (`0x20` through `0x7E`) for both producer paths. NULL or empty
  labels are rejected. This publisher policy does not change the serialized
  table layout; bytes after the label terminator remain zero-padded.
- Rejects all overlaps, including exact duplicates.
- Applies overlap validation to actual addresses before redacting hidden
  addresses.
- Rejects registration after finalization.
- Limits the table to 64 entries.
- Continues publishing valid entries after rejecting an invalid registration.

Revision 1 producers and consumers must follow these policies to ensure
consistent validation and publication behavior.

## Security and Privacy

The table exposes physical addresses, sizes, categories, and labels to software
that can retrieve firmware tables. Producers must not include secrets, product
codenames, unique device information, or memory contents in a label.

Only authoritative firmware producers should register entries. Consumers must
treat the table as untrusted input and validate its signature, length, revision,
checksum, entry count, strings, and arithmetic before using it.

RMEM is diagnostic metadata. It does not grant access to a reported range and
must not be used as the sole source for access-control or memory-ownership
decisions.

## Windows Retrieval

For retrieving and validating the firmware-published table, follow
[Windows retrieval and consumer validation](https://learn.microsoft.com/en-us/windows-hardware/drivers/bringup/acpi-reserved-memory-reporting-table#windows-retrieval-and-consumer-validation)
in the Microsoft RMEM documentation. That section also links to the maintained
PowerShell retrieval and diagnostic example.

The example reads system accounting and table metadata; it does not access the
reported physical-memory ranges.

## Platform Integration

To evaluate RMEM on a platform:

1. Add `MdeModulePkg/Universal/Acpi/RmemAcpiDxe/RmemAcpiDxe.inf` to the platform
   DSC and firmware-volume FDF.
2. Create RMEM GUID HOBs for authoritative reservations known before DXE,
   register reservations through the protocol as described under
   [DXE Producers](#dxe-producers), or use both paths.
3. Assign each reservation to one producer and avoid conflicting ranges.
4. Retrieve the resulting table through the operating system's supported ACPI
   table interface and validate it before decoding entries.

## Copyright

Copyright (c) Microsoft Corporation.
SPDX-License-Identifier: BSD-2-Clause-Patent
