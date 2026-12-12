# Support for RISC-V QEMU virt platform

## Overview
RISC-V QEMU 'virt' is a generic platform which does not correspond to any real
hardware.

EDK2 for RISC-V virt platform is a payload (S-mode) for the previous stage M-mode
firmware like OpenSBI. It follows PEI less design.

The minimum QEMU version required is
**[8.1](https://wiki.qemu.org/Planning/8.1)** or with commit
[7efd65423a](https://github.com/qemu/qemu/commit/7efd65423ab22e6f5890ca08ae40c84d6660242f)
which supports separate pflash devices for EDK2 code and variable storage.

## Get edk2 sources

    git clone --recurse-submodule git@github.com:tianocore/edk2.git

## Build

### Using GCC toolchain
**Prerequisite**: RISC-V GNU compiler toolchain should be installed.

    export WORKSPACE=`pwd`
    export GCC_RISCV64_PREFIX=riscv64-linux-gnu-
    export PACKAGES_PATH=$WORKSPACE/edk2
    export EDK_TOOLS_PATH=$WORKSPACE/edk2/BaseTools
    source edk2/edksetup.sh --reconfig
    make -C edk2/BaseTools
    source edk2/edksetup.sh BaseTools
    build -a RISCV64 --buildtarget RELEASE -p OvmfPkg/RiscVVirt/RiscVVirtQemu.dsc -t GCC

### Using CLANGDWARF toolchain (clang + lld)
**Prerequisite**: LLVM toolchain with clang and lld should be installed.

    export WORKSPACE=`pwd`
    export CLANGDWARF_BIN=/usr/bin/
    export PACKAGES_PATH=$WORKSPACE/edk2
    export EDK_TOOLS_PATH=$WORKSPACE/edk2/BaseTools
    source edk2/edksetup.sh --reconfig
    make -C edk2/BaseTools
    source edk2/edksetup.sh BaseTools
    build -a RISCV64 --buildtarget RELEASE -p OvmfPkg/RiscVVirt/RiscVVirtQemu.dsc -t CLANGDWARF

After a successful build, two files namely **RISCV_VIRT_CODE.fd** and **RISCV_VIRT_VARS.fd** are created.

## Test
Below example shows how to boot openSUSE Tumbleweed E20.

1) RISC-V QEMU pflash devices should be of of size 32MiB.

    `truncate -s 32M RISCV_VIRT_CODE.fd`

    `truncate -s 32M RISCV_VIRT_VARS.fd`

2) Running QEMU

        qemu-system-riscv64 \
        -M virt,pflash0=pflash0,pflash1=pflash1,acpi=off \
        -m 4096 -smp 2 \
        -serial mon:stdio \
        -device virtio-gpu-pci -full-screen \
        -device qemu-xhci \
        -device usb-kbd \
        -device virtio-rng-pci \
        -blockdev node-name=pflash0,driver=file,read-only=on,filename=RISCV_VIRT_CODE.fd \
        -blockdev node-name=pflash1,driver=file,filename=RISCV_VIRT_VARS.fd \
        -netdev user,id=net0 \
        -device virtio-net-pci,netdev=net0 \
        -device virtio-blk-device,drive=hd0 \
        -drive file=openSUSE-Tumbleweed-RISC-V-E20-efi.riscv64.raw,format=raw,id=hd0

    Note: the `acpi=off` machine property is specified because Linux guest
    support for ACPI (that is, the ACPI consumer side) is a work in progress.
    Currently, `acpi=off` is recommended unless you are developing ACPI support
    yourself.

3) Running QEMU with direct kernel boot

    The following example boots the same guest, but loads the kernel image and
    the initial RAM disk (which were extracted from
    `openSUSE-Tumbleweed-RISC-V-E20-efi.riscv64.raw`) from the host filesystem.
    It also sets the guest kernel command line on the QEMU command line.

        CMDLINE=(root=UUID=76d9b92d-09e9-4df0-8262-c1a7a466f2bc
                 systemd.show_status=1
                 ignore_loglevel
                 console=ttyS0
                 earlycon=uart8250,mmio,0x10000000)

        qemu-system-riscv64 \
        -M virt,pflash0=pflash0,pflash1=pflash1,acpi=off \
        -m 4096 -smp 2 \
        -serial mon:stdio \
        -device virtio-gpu-pci -full-screen \
        -device qemu-xhci \
        -device usb-kbd \
        -device virtio-rng-pci \
        -blockdev node-name=pflash0,driver=file,read-only=on,filename=RISCV_VIRT_CODE.fd \
        -blockdev node-name=pflash1,driver=file,filename=RISCV_VIRT_VARS.fd \
        -netdev user,id=net0 \
        -device virtio-net-pci,netdev=net0 \
        -device virtio-blk-device,drive=hd0 \
        -drive file=openSUSE-Tumbleweed-RISC-V-E20-efi.riscv64.raw,format=raw,id=hd0 \
        -kernel Image-6.5.2-1-default \
        -initrd initrd-6.5.2-1-default \
        -append "${CMDLINE[*]}"

## Test with your own OpenSBI binary
Using the above QEMU command lines, **RISCV_VIRT_CODE.fd** is launched by the
OpenSBI binary that is bundled with QEMU. You can build your own OpenSBI binary
as well:

    OPENSBI_DIR=...
    git clone https://github.com/riscv/opensbi.git $OPENSBI_DIR
    make -C $OPENSBI_DIR \
        -j $(getconf _NPROCESSORS_ONLN) \
        CROSS_COMPILE=riscv64-linux-gnu- \
        PLATFORM=generic

then specify that binary for QEMU, with the following additional command line
option:

    -bios $OPENSBI_DIR/build/platform/generic/firmware/fw_dynamic.bin

Note that the above only makes a difference with software emulation (which you
can force with `-M accel=tcg`). With hardware virtualization (`-M accel=kvm`),
KVM services the SBI (Supervisor Binary Interface) calls internally, therefore
any OpenSBI binary specified with `-bios` is rejected.

## ACPI tables generated by DynamicTablesPkg (DYNAMIC_TABLES_FRAMEWORK)

`-D DYNAMIC_TABLES_FRAMEWORK` builds the same firmware with one difference:
the ACPI tables (and the SMBIOS structures) are generated in the firmware by
DynamicTablesPkg from the platform Device Tree, instead of being copied from
QEMU's fw_cfg blobs by `OvmfPkg/AcpiPlatformDxe` and
`OvmfPkg/SmbiosPlatformDxe`. Nothing in this image reads `etc/table-loader`,
so it runs unchanged on any machine that hands it an equivalent Device Tree
(QEMU virt, or a simulator modelling the same platform), and two such machines
yield identical tables. Without the option the image is unchanged.

    build -a RISCV64 -t GCC -p OvmfPkg/RiscVVirt/RiscVVirtQemu.dsc -D DYNAMIC_TABLES_FRAMEWORK

How it fits together:

* `RiscVVirtCfgMgrDxe` is the Configuration Manager (derived from
  `ArmVirtPkg/KvmtoolCfgMgrDxe`). It parses the FDT from the FDT HOB with
  `FdtHwInfoParserLib` into Configuration Manager objects, adds the platform
  policy a Device Tree does not carry (the table list, the power-management
  profile, an empty DSDT, the SMBIOS objects), and installs
  `gEdkiiPlatformHasAcpiGuid` (or, with `PcdForceNoAcpi`,
  `gEdkiiPlatformHasDeviceTreeGuid` and no tables).
* `DynamicTableManagerDxe` asks it for the table list and calls the
  generators that `DynamicTableFactoryDxe` registers.

| Table | Generator | Built from (Device Tree) |
| --- | --- | --- |
| FACP | AcpiFadtLib | power-management profile (CM policy) |
| APIC (MADT) | AcpiMadtLibRiscV | `cpus`, IMSIC (`riscv,imsics`), APLIC (`riscv,aplic`) or PLIC |
| RHCT | AcpiRhctLibRiscV | `timebase-frequency`, `riscv,isa`, `mmu-type`, `riscv,cbo*-block-size` |
| DSDT | AcpiRawLib | static, empty `\_SB` (`RiscVVirtCfgMgrDxe/AslTables/Dsdt.asl`) |
| SPCR + SSDT COM1 | AcpiSpcrLib | the `stdout-path` UART |
| PPTT | AcpiPpttLib | `cpus/cpu-map` (generic topology parser) |
| SSDT CPU topology | AcpiSsdtCpuTopologyLib | `cpus`, `cpus/cpu-map` (generic topology parser) |
| SSDT APLIC/PLIC | AcpiSsdtPlicAplicLib | the S-level APLIC (or PLIC) |
| MCFG, SSDT PCIe | AcpiMcfgLib, AcpiSsdtPcieLib | `pci-host-ecam-generic` (dropped when absent) |
| RIMT | AcpiRimtLibRiscV | `riscv,iommu`, `riscv,pci-iommu`, host bridge `iommu-map` (dropped when absent) |
| SSDT IOMMU | AcpiSsdtRiscVIommuLib | platform `riscv,iommu` nodes (dropped when absent) |
| SMBIOS 0, 1, 3, 4, 16, 17, 19, 32, 44 | SmbiosType*Lib | `memory`, `cpus`, `timebase-frequency`, the SBI base extension, platform policy |

Notes:

* The console UART's `_HID` is `RSCV0003` (the RISC-V generic 16550A ID,
  `PcdNonBsaCompliant16550SerialHid`): a `PNP0501` device is bound only
  through Linux's PNP bus, which enumerates before the APLIC that owns the
  UART's interrupt has probed.
* PCI INTx is described with PCI Interrupt Link Devices that carry the
  trigger mode and polarity of the Device Tree `interrupt-map`;
  `-D PCI_INTX_LINKS=FALSE` restores hardwired `_PRT` entries.
* Only ACPI 2.0+ tables are exposed (no RSDT), and the PCIe host bridge
  `_CRS` has no I/O window (RISC-V BRS ACPI_010, AML_010).
* Linux 6.19 rejects an IMSIC MADT entry whose Number of Guest Interrupt
  Identities is zero, which ACPI 6.6 Table 5.57 requires when no guest
  interrupt files exist; give QEMU guest files (`aia-guests=N` with the H
  extension) to boot such a kernel.
