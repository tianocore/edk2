# Title: SPI Host Controller, Configuration, I/O, and NOR Flash PPIs

## Status: Draft

## Document: UEFI Platform Initialization Specification Version 1.11

## License

SPDX-License-Identifier: CC-BY-4.0

## Submitter: [TianoCore Community](https://www.tianocore.org)

## Summary of the change

Add four PEIM-to-PEIM interfaces (PPIs) for SPI devices. Each PPI has the same structure as an SPI protocol that the PI Specification already defines:

| PPI | Same structure as | Protocol introduced in |
| --- | --- | --- |
| EFI_PEI_SPI_HC_PPI | EFI_SPI_HC_PROTOCOL | PI 1.8 A |
| EFI_PEI_SPI_CONFIGURATION_PPI | EFI_SPI_CONFIGURATION_PROTOCOL | PI 1.8 A |
| EFI_PEI_SPI_IO_PPI | EFI_SPI_IO_PROTOCOL | PI 1.8 A |
| EFI_PEI_SPI_NOR_FLASH_PPI | EFI_SPI_NOR_FLASH_PROTOCOL | PI 1.6 |

EFI_PEI_SPI_HC_PPI, EFI_PEI_SPI_CONFIGURATION_PPI, and EFI_PEI_SPI_NOR_FLASH_PPI each have a new GUID. EFI_PEI_SPI_IO_PPI has no fixed GUID. One instance is installed for each SPI peripheral, under the GUID in that peripheral's SpiPeripheralDriverGuid field. This matches how EFI_SPI_IO_PROTOCOL is installed in DXE.

## Benefits of the change

The PI Specification defines the SPI host controller, configuration, I/O, and NOR flash interfaces only as DXE and SMM protocols. PEI code that must access SPI NOR flash, for example to read or update a firmware volume or board data before DXE, has no standard interface and must call silicon-specific code directly.

The new PPIs give PEI the same layers that DXE has: board configuration, host controller, bus, and peripheral driver. Because the structures match the protocols:

- A platform describes its SPI buses and peripherals with the same EFI_SPI_BUS and EFI_SPI_PERIPHERAL structures in PEI and DXE.
- One implementation of the host controller, bus, and NOR flash logic can serve PEI, DXE, and SMM. Only the code that installs the interface differs.
- A PEIM that uses SPI NOR flash is written against a standard interface rather than a silicon-specific one.

## Impact of the change

The change only adds interfaces. No existing protocol GUID, structure, function, or calling convention changes.

Platforms that do not produce the new PPIs are not affected. Platforms that produce them must supply a SPI host controller implementation and an SPI configuration for PEI.

## Detailed description of the change [normative updates]

Add the following section to the Serial Peripheral Interface (SPI) chapter of Volume 5, after the definitions of the SPI protocols.

### SPI PPIs

#### Common rules

Each PPI in this section has the members, member semantics, parameters, and return values of the protocol whose structure it shares, with these exceptions:

1. PEI has no task priority levels. Text in a protocol member description that limits the call to a TPL, such as "This routine must be called at or below TPL_NOTIFY", does not apply.
2. A PPI is installed with the PEI Services InstallPpi() service and located with LocatePpi() or NotifyPpi(). It is not installed on a handle.
3. Where a protocol member description refers to another SPI protocol, the PPI member refers to the matching PPI in this section. For example, EFI_PEI_SPI_IO_PPI uses EFI_PEI_SPI_HC_PPI where EFI_SPI_IO_PROTOCOL uses EFI_SPI_HC_PROTOCOL.
4. These data types are used unchanged: EFI_SPI_PART, EFI_SPI_BUS, EFI_SPI_PERIPHERAL, EFI_SPI_BUS_TRANSACTION, EFI_SPI_TRANSACTION_TYPE, the EFI_SPI_CHIP_SELECT and EFI_SPI_CLOCK function types, and the HC_*, SPI_IO_*, and SPI_PART_SUPPORTS_* attribute bits.

#### EFI_PEI_SPI_HC_PPI

**Summary**

Provides SPI host controller support in PEI. Its members are the same as those of EFI_SPI_HC_PROTOCOL.

**GUID**

```c
#define EFI_PEI_SPI_HC_PPI_GUID \
  { 0x8f8f8b8e, 0x6c2a, 0x4d3e, \
    { 0x9a, 0x11, 0x2b, 0x7c, 0x5d, 0x0e, 0x84, 0x21 }}
```

**PPI Interface Structure**

```c
typedef EFI_SPI_HC_PROTOCOL EFI_PEI_SPI_HC_PPI;
```

The structure contains Attributes, FrameSizeSupportMask, MaximumTransferBytes, ChipSelect(), Clock(), and Transaction(), as defined for EFI_SPI_HC_PROTOCOL.

**Description**

A host controller PEIM installs one EFI_PEI_SPI_HC_PPI for each SPI host controller it manages. FrameSizeSupportMask and MaximumTransferBytes must not be zero. The PPI is consumed only by the SPI bus PEIM. Peripheral drivers use EFI_PEI_SPI_IO_PPI.

#### EFI_PEI_SPI_CONFIGURATION_PPI

**Summary**

Describes the SPI buses and SPI peripherals on the platform in PEI. Its members are the same as those of EFI_SPI_CONFIGURATION_PROTOCOL.

**GUID**

```c
#define EFI_PEI_SPI_CONFIGURATION_PPI_GUID \
  { 0x2d6a1c74, 0x9b3f, 0x4e58, \
    { 0xa2, 0x0d, 0x71, 0x36, 0x5f, 0x8c, 0x19, 0xb4 }}
```

**PPI Interface Structure**

```c
typedef EFI_SPI_CONFIGURATION_PROTOCOL EFI_PEI_SPI_CONFIGURATION_PPI;
```

The structure contains BusCount and Buslist, as defined for EFI_SPI_CONFIGURATION_PROTOCOL.

**Description**

Board-specific code installs this PPI. Each EFI_SPI_BUS in Buslist identifies its host controller with ControllerPath. Each EFI_SPI_PERIPHERAL sets SpiPeripheralDriverGuid to the GUID of the PEI peripheral driver that manages it. That GUID may differ from the one used for the same peripheral in the DXE configuration.

#### EFI_PEI_SPI_IO_PPI

**Summary**

Gives a peripheral driver access to one SPI peripheral in PEI. Its members are the same as those of EFI_SPI_IO_PROTOCOL.

**GUID**

None. Each instance is installed under the GUID in the SpiPeripheralDriverGuid field of the EFI_SPI_PERIPHERAL that the instance manages.

**PPI Interface Structure**

```c
typedef EFI_SPI_IO_PROTOCOL EFI_PEI_SPI_IO_PPI;
```

The structure contains SpiPeripheral, OriginalSpiPeripheral, FrameSizeSupportMask, MaximumTransferBytes, Attributes, LegacySpiProtocol, Transaction(), and UpdateSpiPeripheral(), as defined for EFI_SPI_IO_PROTOCOL.

**Description**

The SPI bus PEIM installs one EFI_PEI_SPI_IO_PPI for each EFI_SPI_PERIPHERAL on each bus in EFI_PEI_SPI_CONFIGURATION_PPI whose ControllerPath matches the host controller it uses. When the bus PEIM installs an instance:

- SpiPeripheral and OriginalSpiPeripheral point to the EFI_SPI_PERIPHERAL.
- FrameSizeSupportMask and MaximumTransferBytes are copied from EFI_PEI_SPI_HC_PPI.
- Attributes sets SPI_IO_TRANSFER_SIZE_INCLUDES_ADDRESS, SPI_IO_TRANSFER_SIZE_INCLUDES_OPCODE, SPI_IO_SUPPORTS_8_BIT_DATA_BUS_WIDTH, SPI_IO_SUPPORTS_4_BIT_DATA_BUS_WIDTH, and SPI_IO_SUPPORTS_2_BIT_DATA_BUS_WIDTH from the matching HC_* bits in EFI_PEI_SPI_HC_PPI.Attributes.
- LegacySpiProtocol is NULL. This specification defines no PEI legacy SPI controller interface.

A peripheral driver PEIM finds its instances with NotifyPpi() or LocatePpi() and its own driver GUID.

#### EFI_PEI_SPI_NOR_FLASH_PPI

**Summary**

Provides read, write, erase, and status access to an SPI NOR flash device in PEI. Its members are the same as those of EFI_SPI_NOR_FLASH_PROTOCOL.

**GUID**

```c
#define EFI_PEI_SPI_NOR_FLASH_PPI_GUID \
  { 0x0b9e6f3a, 0x4c72, 0x4f9d, \
    { 0x8e, 0x53, 0x1a, 0x6b, 0x27, 0xd4, 0x90, 0x3c }}
```

**PPI Interface Structure**

```c
typedef EFI_SPI_NOR_FLASH_PROTOCOL EFI_PEI_SPI_NOR_FLASH_PPI;
```

The structure contains SpiPeripheral, FlashSize, Deviceid, EraseBlockBytes, GetFlashid(), ReadData(), LfReadData(), ReadStatus(), WriteStatus(), WriteData(), and Erase(), as defined for EFI_SPI_NOR_FLASH_PROTOCOL.

**Description**

A NOR flash peripheral driver PEIM installs one EFI_PEI_SPI_NOR_FLASH_PPI for each EFI_PEI_SPI_IO_PPI instance it manages. A consumer that needs a particular device uses LocatePpi() with an instance number and checks SpiPeripheral to select it.

#### PEI dispatch order

1. Board-specific code installs EFI_PEI_SPI_CONFIGURATION_PPI.
2. A host controller PEIM installs EFI_PEI_SPI_HC_PPI.
3. The SPI bus PEIM runs after both PPIs are installed and installs EFI_PEI_SPI_IO_PPI instances as described above.
4. A peripheral driver PEIM runs after its EFI_PEI_SPI_IO_PPI instances are installed. A NOR flash driver then installs EFI_PEI_SPI_NOR_FLASH_PPI.

A producer that installs any of these PPIs before permanent memory is installed must keep the PPI and its descriptor valid across temporary RAM migration.

## Special Instructions

Each PPI is defined as a typedef of the matching protocol type, both in this specification text and in the EDK II headers, so the member layout is identical by definition. The PI Specification Working Group is asked to confirm this approach or to request standalone structure definitions instead. If a later revision changes the layout of a PPI, the typedef must become a separate structure definition.

Header files for these PPIs belong in MdePkg/Include/Ppi: SpiHc.h, SpiConfiguration.h, SpiIo.h, and SpiNorFlash.h. Because of the typedef, one implementation of the host controller, bus, and NOR flash logic can serve PEI, DXE, and SMM.

The EDK II reference implementation is in MdeModulePkg and is not part of this specification change:

- MdeModulePkg/Bus/Spi/SpiHc/SpiHcPei.inf produces EFI_PEI_SPI_HC_PPI. It gets host controller details from SpiHcPlatformLib.
- MdeModulePkg/Bus/Spi/SpiBus/SpiBusPei.inf consumes EFI_PEI_SPI_HC_PPI and EFI_PEI_SPI_CONFIGURATION_PPI and produces EFI_PEI_SPI_IO_PPI. It gets the host controller device path from SpiHcPlatformLib.
- MdeModulePkg/Bus/Spi/SpiNorFlashJedecSfdp/SpiNorFlashJedecSfdpPei.inf consumes EFI_PEI_SPI_IO_PPI under gEdk2JedecSfdpSpiPeiDriverGuid and produces EFI_PEI_SPI_NOR_FLASH_PPI.

gEdk2JedecSfdpSpiPeiDriverGuid is an EDK II GUID declared in MdeModulePkg.dec. It is not part of this specification change.

The reference PEIMs allocate their PPI instances from the PEI heap, so each one has gEfiPeiMemoryDiscoveredPpiGuid in its dependency expression and runs only after permanent memory is installed.

EDKII_SPI_NOR_FLASH_PROTOCOL_EX is an EDK II extension, not a PI interface, and has no PPI in this proposal.

The PI Specification Working Group should confirm where the section goes in Volume 5.
