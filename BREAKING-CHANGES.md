# EDK II Breaking Changes

This file is the in-tree record of breaking changes in EDK II. Each breaking change has a single entry that is added
in the pull request that introduces the change and updated in any later pull request that changes its state. The file
is organized by stable tag milestone with most recent first.

Within a given section, each breaking change is added after existing entries so they are in chronological merge order
within the section.

For the full process, including the breaking change taxonomy, deprecation timeline, required entry content, and GitHub
issue requirements, see the [Breaking Change and Release Process for EDK II](https://raw.githubusercontent.com/tianocore/tianocore-wiki.github.io/refs/heads/main/rfc/text/0003-edk2-breaking-change-and-release-process.md)
RFC.

## edk2-stable202702

- Milestone: [edk2-stable202702](https://github.com/tianocore/edk2/milestone/7)

### edk2-stable202702: Source-Level Breaking Changes

#### edk2-stable202702: Changes with Removal

##### Breaking Change: Prefix the SMBIOS System Slots Slot Information enumerators

- **Status**: Deprecation Active
- **Tracking Issue**: [tianocore/edk2#13644](https://github.com/tianocore/edk2/issues/13644)
- **Deprecation Issue**: [tianocore/edk2#13645](https://github.com/tianocore/edk2/issues/13645)
- **Removal Issue**: [tianocore/edk2#13646](https://github.com/tianocore/edk2/issues/13646)
- **Pull Request**: [tianocore/edk2#13542](https://github.com/tianocore/edk2/pull/13542)
- **Type**: Source-Level (Removal) - API removal (public identifier rename)

**What changed**: New `SlotInformation`-prefixed enumerators were added to `MISC_SLOT_INFORMATION` in
`MdePkg/Include/IndustryStandard/SmBios.h`. The existing generic enumerators are kept unchanged and are deprecated.

**What is removed**: The deprecated `MISC_SLOT_INFORMATION` enumerators `Others`, `Gen1`, `Gen2`, `Gen3`, `Gen4`,
`Gen5` and `Gen6`.

**Why it changed**: The previous enumerator names are too generic and can conflict with identifiers defined by any
module that includes `SmBios.h`. All other System Slots enumerations in the header already use a field-specific prefix.

**What replaces it**:

- `Others` is replaced by `SlotInformationOthers`.
- `Gen1` is replaced by `SlotInformationGen1`.
- `Gen2` is replaced by `SlotInformationGen2`.
- `Gen3` is replaced by `SlotInformationGen3`.
- `Gen4` is replaced by `SlotInformationGen4`.
- `Gen5` is replaced by `SlotInformationGen5`.
- `Gen6` is replaced by `SlotInformationGen6`.

Each replacement has the same value as the enumerator it replaces, except `SlotInformationGen2`, which uses the
SMBIOS-defined value 0x02. The incorrect `Gen2` value (0x01) is fixed in
[tianocore/edk2#13565](https://github.com/tianocore/edk2/pull/13565).

**How to migrate**: Replace the deprecated enumerator names with the `SlotInformation`-prefixed names listed above.
The DynamicTablesPkg `SmbiosType9Generator` migration in
[tianocore/edk2#13654](https://github.com/tianocore/edk2/pull/13654) is the in-tree example.

**Breaking conditions**: After removal, out-of-tree code that still references the deprecated enumerator names fails
to build. No consumer was found in the current edk2-platforms repository. The only edk2 consumer,
`SmbiosType9Generator`, is migrated in [tianocore/edk2#13654](https://github.com/tianocore/edk2/pull/13654) after
this change merges.

**Earliest removal**: edk2-stable202705, if the deprecation merges before the edk2-stable202702 soft freeze.

**Companion PR**: None required; no edk2-platforms consumer was identified.

##### Breaking Change: Remove Load Module at Fixed Address Support

- **Status**: Removed
- **Tracking Issue**: [tianocore/edk2#13598](https://github.com/tianocore/edk2/issues/13598)
- **Deprecation Issue**: [tianocore/edk2#13600](https://github.com/tianocore/edk2/issues/13600)
- **Removal Issue**: [tianocore/edk2#13601](https://github.com/tianocore/edk2/issues/13601)
- **Pull Request**: [tianocore/edk2#13613](https://github.com/tianocore/edk2/pull/13613)
- **Type**: Source-Level (Removal) - PCD removal and GUID removal;
  Behavioral - Changed module placement; Build-System - BaseTools change

**What changed**: Load Module at Fixed Address (LMFA) support is removed from PEI, DXE, and SMM, together with
the associated BaseTools support and PCD declarations, as discussed in the
[RFC](https://github.com/tianocore/tianocore-wiki.github.io/pull/48).
The removal uses the maintainer-approved dead-code exception to the deprecation timeline.

**What is removed**: Build-time assignment of module load addresses and the firmware loader paths that honor
those addresses, including LMFA range reservations, allocation bitmaps, the
`EFI_LOAD_FIXED_ADDRESS_CONFIGURATION_TABLE` and `gLoadFixedAddressConfigurationTableGuid`, BaseTools LMFA
rebasing and fixed-address report generation, and the `FIX_LOAD_TOP_MEMORY_ADDRESS` DSC setting.
The `Guid/LoadModuleAtFixedAddress.h` header and the following PCDs are also removed from `MdeModulePkg`:

- `gEfiMdeModulePkgTokenSpaceGuid.PcdLoadModuleAtFixAddressEnable`
- `gEfiMdeModulePkgTokenSpaceGuid.PcdLoadFixAddressPeiCodePageNumber`
- `gEfiMdeModulePkgTokenSpaceGuid.PcdLoadFixAddressBootTimeCodePageNumber`
- `gEfiMdeModulePkgTokenSpaceGuid.PcdLoadFixAddressRuntimeCodePageNumber`
- `gEfiMdeModulePkgTokenSpaceGuid.PcdLoadFixAddressSmmCodePageNumber`

The following BaseTools command-line interfaces are removed:

- `GenFds -s` / `--specifyaddress`
- `GenFw --address`
- `build -Y FIXED_ADDRESS`

`GenFw --rebase` no longer writes LMFA load-address metadata into the PE section-header fields
`PointerToRelocations` and `PointerToLinenumbers`.

**Why it changed**: LMFA was introduced to simplify debugging by making module addresses predictable. No active
consumers were identified during the RFC review and
[mailing-list usage poll](https://edk2.groups.io/g/devel/topic/121430349), and no upstream platform is known to enable
it. Retaining the feature adds maintenance across BaseTools and multiple firmware cores, lacks known upstream boot
coverage, and preserves predictable code placement, including in SMM. Testing reported during RFC review also
encountered boot hangs and assertions.

**What replaces it**: The existing allocation and relocation paths used when LMFA is disabled. Debuggers and analysis
tools should discover actual module load addresses at runtime rather than assume build-assigned addresses.
Ordinary PE/COFF rebasing, execute-in-place (XIP) support, FV map generation, and execution-order reports remain
available. LMFA was not a fixed-placement guarantee; it could fall back to normal loading.

**How to migrate**:

1. Before adopting the removal, disable LMFA in the previous revision by setting
   `gEfiMdeModulePkgTokenSpaceGuid.PcdLoadModuleAtFixAddressEnable` to `0`, and verify that the platform boots
   without build-assigned module addresses.
2. Remove `FIX_LOAD_TOP_MEMORY_ADDRESS` and all five LMFA PCD settings listed above from platform build
   configuration, even if they are set to `0`. Remove dependencies on the LMFA header, configuration table, and GUID.
3. Remove `GenFds -s` / `--specifyaddress`, `GenFw --address`, and `build -Y FIXED_ADDRESS` from build scripts.
   Use `GenFw --rebase` only when ordinary PE/COFF rebasing is needed; it does not replace LMFA metadata generation.
4. Update debuggers, scripts, and crash-analysis workflows to use actual load addresses from debug logs,
   module-load records, debug-agent notifications, or exported module information instead of LMFA-generated maps.
   Stop consuming LMFA load-address metadata from PE section headers. Record module-load information with traces
   or crash dumps when offline symbolization is required.
5. Replace any inter-module assumptions about fixed image addresses with defined interfaces such as protocols,
   PPIs, HOBs, or configuration tables. For execute-in-place requirements, use deliberately XIP-capable images rather
   than LMFA-assigned RAM addresses.

**Breaking conditions**: Functionality removal affects platforms that enable LMFA with a nonzero
`PcdLoadModuleAtFixAddressEnable`, or tooling that depends on LMFA-assigned addresses, maps, or configuration data.
Platforms with LMFA disabled continue to use their existing loader paths, but build configurations that still
reference any of the five PCDs must be updated, even if they set the values to `0`. Source code that includes the
removed header or references the configuration-table type or GUID must also be updated. Build scripts using the
removed BaseTools options must be updated regardless of whether LMFA was enabled.

**Earliest removal**: edk2-stable202702, under the maintainer-approved dead-code exception to the deprecation
timeline. LMFA functionality, its BaseTools support, its configuration table, and all five PCD declarations are
removed together.

**Compatibility window**: The dead-code exception permits removal without the normal period of functional
coexistence. There is no separate compatibility window for the PCD declarations; platform configurations must
remove references to all five PCDs before adopting the removal.

**Companion PR**: TBA. The companion `edk2-platforms` PR will remove disabled LMFA PCD settings from platform DSC
files and must be coordinated with the edk2 changes.

#### edk2-stable202702: Changes without Removal

None

### edk2-stable202702: Behavioral Breaking Changes

None

### edk2-stable202702: Build-System Breaking Changes

None

---

## edk2-stable202611

- Milestone: [edk2-stable202611](https://github.com/tianocore/edk2/milestone/6)

### edk2-stable202611: Source-Level Breaking Changes

#### edk2-stable202611: Changes with Removal

##### Breaking Change: Remove MSVC AArch64 Support

- **Status**: Announced
- **Tracking Issue**: [tianocore/edk2#13176](https://github.com/tianocore/edk2/issues/13176)
- **Deprecation Issue**: N/A (no deprecation possible)
- **Removal Issue**: [tianocore/edk2#13177](https://github.com/tianocore/edk2/issues/13177)
- **Pull Request**: TBA
- **Type**: Build-System (Removal) - BaseTools Change

**What changed**: [TianoCore RFC0004](https://github.com/tianocore/tianocore-wiki.github.io/blob/main/rfc/text/0004-drop-msvc-aarch64-support.md)
approved removal of the MSVC AARCH64 toolchain.

**What is removed**: The BaseTools MSVC AARCH64 tool definitions and any MSVC AARCH64 specific code.

**Why it changed**: See the RFC for full details.

**What replaces it**: CLANGPDB AARCH64 is the recommended migration toolchain as it has a superset of the capabilities
of MSVC AARCH64, most importantly edk2 supports building platforms with it. See the RFC for full details.

**How to migrate**: Stop using MSVC AARCH64 and use CLANGPDB AARCH64 instead.

**Breaking conditions**: Affects anyone building with MSVC AARCH64 today. This is only believed to be EFI_APPLICATION
developments (and even those are a subset) as significant downstream changes are required for platforms to build with
the toolchain.

**Earliest removal**: edk2-stable202702

##### Breaking Change: Move ArmTransferListLib from ArmPkg to MdePkg

- **Status**: Removed
- **Tracking Issue**: [tianocore/edk2#13199](https://github.com/tianocore/edk2/issues/13199)
- **Pull Request**: [tianocore/edk2#12346](https://github.com/tianocore/edk2/pull/12346)
- **Deprecation Issue**: N/A
- **Removal Issue**: N/A
- **Type**: Source-Level (Removal) - Library and header path relocation;
  Build-System - Submodule addition

**What changed**: `ArmTransferListLib` and its associated public Transfer
List interfaces moved from `ArmPkg` to `MdePkg`. The implementation now uses
the `MdePkg/Library/ArmTransferListLib/libtl` git submodule.

**Why it changed**: Transfer Lists provide a generic firmware handoff
mechanism and are not specific to `ArmPkg`. Moving these interfaces to
`MdePkg` makes them available from a common package location.

**What was removed**: The `ArmPkg` implementation of
`ArmTransferListLib`, its library class declaration, and the associated
public Transfer List headers were removed from `ArmPkg`.

**What replaces it**: The library implementation, backed by the `libtl`
submodule, the library class declaration, and public headers are now provided
by `MdePkg`.

**How to migrate**: Replace this library mapping:

```text
ArmTransferListLib|ArmPkg/Library/ArmTransferListLib/ArmTransferListLib.inf
```

with:

```text
ArmTransferListLib|MdePkg/Library/ArmTransferListLib/ArmTransferListLib.inf
```

Modules that consume the public Transfer List interfaces must add
`MdePkg/MdePkg.dec` to their package dependencies. The existing
`<Library/ArmTransferListLib.h>` and
`<IndustryStandard/ArmTransferList.h>` include forms remain unchanged.
Build environments must also initialize the new submodule, for example with
`git submodule update --init --recursive`.

**Breaking conditions**: Out-of-tree platforms or modules that directly
reference the removed `ArmPkg` library, package declaration, or header paths
will fail to build until they use the corresponding `MdePkg` interfaces.
Build environments that do not initialize the new `libtl` submodule will also
fail to build `ArmTransferListLib`.

**Earliest removal**: The old `ArmPkg` paths are removed by this change in
the `edk2-stable202611` development cycle.

**Compatibility window**: This change does not provide the usual
compatibility window because the pull request was created before the breaking
change process took effect. The relocation and removal are therefore completed
together in the `edk2-stable202611` development cycle.

**Companion PR**:
[tianocore/edk2-platforms#1010](https://github.com/tianocore/edk2-platforms/pull/1010)


#### edk2-stable202611: Changes without Removal

##### Breaking Change: Rename the DMC-620 PMU Dynamic Tables interfaces

- **Status**: Announced
- **Tracking Issue**: [tianocore/edk2#13070](https://github.com/tianocore/edk2/issues/13070)
- **Pull Request**: [tianocore/edk2#12994](https://github.com/tianocore/edk2/pull/12994)
- **Type**: Source-Level (Non-removal) - Public identifier, structure,
  structure member, generator symbol, file, and library path rename

**What changed**: The DMC-620 PMU Dynamic Tables interfaces and SSDT
generator were renamed to use the DMC PMU terminology adopted by the
ACPI for Arm Components 1.3 Platform Design Document. The
table-generator ID, Configuration Manager object IDs and structures,
structure member, generator symbol, source files and library path were
renamed. The generated AML, `ARMHD620` hardware identifier and generator
behaviour are unchanged.

**Why it changed**: ACPI for Arm Components 1.3 updates the relevant
section and interface terminology from “DMC620 Memory Controller” and
“DMC620 PMU” to “DMC Memory Controller” and “DMC PMU”. The edk2
interfaces are renamed to align with the terminology used by the latest
specification.

**What replaces it**:

- `EStdAcpiTableIdSsdtDmc620Pmu` is replaced by
  `EStdAcpiTableIdSsdtDmcPmu`.
- `EArmObjDmc620PmuSocketInfo` is replaced by
  `EArmObjDmcPmuSocketInfo`.
- `EArmObjDmc620PmuRegInfo` is replaced by `EArmObjDmcPmuRegInfo`.
- `CM_ARM_DMC620_PMU_REG_INFO` is replaced by
  `CM_ARM_DMC_PMU_REG_INFO`.
- `CM_ARM_DMC620_INFO` is replaced by `CM_ARM_DMC_INFO`.
- `Dmc620PmuRegInfoToken` is replaced by `DmcPmuRegInfoToken`.
- `SsdtDmc620PmuGenerator` is replaced by `SsdtDmcPmuGenerator`.
- `AcpiSsdtDmc620PmuLibArm` is replaced by `AcpiSsdtDmcPmuLibArm`.

**How to migrate**: Replace the DMC-620-specific identifiers, structure
names, structure member, generator symbol, filenames and library path with
the DMC PMU equivalents listed above. No platform-data or behavioural changes
are required.

**Breaking conditions**: This affects out-of-tree platforms that consume
the DMC-620 PMU Configuration Manager interfaces or reference the old
generator symbol, filenames or library path. No consumer was found in the
current edk2 or edk2-platforms repositories.

**Companion PR**: None required; no edk2-platforms consumer was identified.

##### Breaking Change: Generalize the CMN SSDT generator

- **Status**: Announced
- **Tracking Issue**: [tianocore/edk2#13060](https://github.com/tianocore/edk2/issues/13060)
- **Pull Request**: [tianocore/edk2#13019](https://github.com/tianocore/edk2/pull/13019)
- **Type**: Source-Level (Non-removal) - Public identifier rename,
  structure layout change, and library path rename

**What changed**: The CMN-600-specific Dynamic Tables interfaces and
generator were generalized to support CMN-600, CMN-650, CMN-700 and
CMN-S3. The Configuration Manager object, table-generator ID, structure,
generator symbols and library paths now use generic CMN terminology.
The generic CMN information structure also identifies the CMN
implementation and describes the optional ROOT resource length.

**Why it changed**: The existing generator names and interfaces implied
that only CMN-600 was supported. Generalizing them allows one generator
to describe multiple CMN implementations while retaining the existing
CMN-600 table-generation behaviour.

**What replaces it**:

- `EStdAcpiTableIdSsdtCmn600` is replaced by
  `EStdAcpiTableIdSsdtCmn`.
- `EArmObjCmn600Info` is replaced by `EArmObjCmnInfo`.
- `CM_ARM_CMN_600_INFO` is replaced by `CM_ARM_CMN_INFO`.
- The `AcpiSsdtCmn600LibArm` generator is replaced by
  `AcpiSsdtCmnLibArm`.

**How to migrate**: Replace the CMN-600-specific identifiers, structure
name, generator symbols and library paths with their generic CMN
equivalents. Initialize `CmnType` to the appropriate `ARM_CMN_TYPE`.
For an existing CMN-600 description, set `CmnType` to
`ArmCmnType600` and `RootNodeBaseAddressLength` to the CMN-600 ROOT
region length. For CMN implementations without a separate ROOT
resource, set `RootNodeBaseAddress` and `RootNodeBaseAddressLength`
to zero.

**Breaking conditions**: This affects out-of-tree platforms that consume
the CMN-600 Dynamic Tables Configuration Manager object or reference the
CMN-600 generator library path. No consumer was found in the current
edk2-platforms repository.

**Companion PR**: None required; no edk2-platforms consumer was identified.

### edk2-stable202611: Behavioral Breaking Changes

##### Breaking Change: IntelTdxX64 enables Secure Boot and omits the UEFI Shell by default

- **Status**: Announced
- **Tracking Issue**: [tianocore/edk2#13218](https://github.com/tianocore/edk2/issues/13218)
- **Type**: Behavioral (Non-removal) - Changed default behavior, security hardening, and error handling

**What changed**: IntelTdxX64 now defaults to `SECURE_BOOT_ENABLE=TRUE` and `BUILD_SHELL=FALSE`. When Secure Boot is
supported, the PEI-less startup also stops on an emulated variable-store initialization failure instead of proceeding
with an invalid store.

**Why it changed**: Booting without Secure Boot verification or with a failed authenticated-variable store can leave
images unverified. Including the UEFI Shell by default exposes an unauthenticated command environment.

**What replaces it**: Secure Boot support is built in and the shell is omitted by default. Both build flags remain
overridable; no API or build option is removed.

**How to migrate**: Sign boot images and provision the Secure Boot keys required by the platform. For development
builds that need the previous defaults, pass `-D SECURE_BOOT_ENABLE=FALSE -D BUILD_SHELL=TRUE`. Fix any invalid
variable-store template rather than relying on startup to continue after initialization fails.

**Breaking conditions**: Affects default IntelTdxX64 builds that rely on the built-in shell or on unsigned boot
images when Secure Boot enforcement is active. An invalid emulated variable-store template now prevents boot when
Secure Boot is supported.

### edk2-stable202611: Build-System Breaking Changes

None

---

## edk2-stable202608

- Milestone: [edk2-stable202608](https://github.com/tianocore/edk2/milestone/5)

> Note: The entries below with "N/A" issues were merged during the edk2-stable202608 development period
> (after the `edk2-stable202605 tag`) and before the breaking change process took effect. They therefore have no
> associated GitHub Tracking, Deprecation, or Removal issues. Each entry links to the pull request that introduced
> the change in place of those issues. This is expected to be a one-time occurrence during the transition to the new
> breaking changes process during the `edk2-stable202608` development period.

### edk2-stable202608: Source-Level Breaking Changes

#### edk2-stable202608: Changes with Removal

##### Breaking Change: AArch64 exception handling relocated from ArmPkg to UefiCpuPkg

- **Status**: Removed
- **Tracking Issue**: N/A (merged before the breaking change process took effect)
- **Deprecation Issue**: N/A
- **Removal Issue**: N/A
- **Pull Request**: [tianocore/edk2#12340](https://github.com/tianocore/edk2/pull/12340)
- **Type**: Source-Level (Removal) - Library class restructure, API removal, and header file removal

**What changed**: AArch64 exception handling was moved from `ArmPkg` to `UefiCpuPkg`. `ArmExceptionLib` and
`DefaultExceptionHandlerLib` were merged into `CpuExceptionHandlerLib`, the `DefaultExceptionHandler()` API was renamed
to `DumpCpuContext()`, and the `ArmPkg/Include/Library/DefaultExceptionHandlerLib.h` public header was removed.

**What is removed**: The `ArmPkg` `ArmExceptionLib` and `DefaultExceptionHandlerLib` library instances, the
`DefaultExceptionHandlerLib.h` public header, and the `DefaultExceptionHandler()` API.

**Why it changed**: To provide consistent exception handling across all CPU architectures (IA32, X64, LoongArch64,
RISCV64, AARCH64) by unifying on the `UefiCpuPkg` `CpuExceptionHandlerLib`.

**What replaces it**: The `UefiCpuPkg` `CpuExceptionHandlerLib` (for example, `DxeCpuExceptionHandlerLib.inf`) and the
`DumpCpuContext()` API declared in the `UefiCpuPkg` `CpuExceptionLib.h` interface.

**How to migrate**: For out-of-tree modules that used `DefaultExceptionHandlerLib`, add `UefiCpuPkg.dec` as a package
dependency and update the platform DSC to map the exception handling library class to `CpuExceptionHandlerLib`. Replace
all `DefaultExceptionHandler()` calls with `DumpCpuContext()`. Remove all references of `ArmExceptionLib` from the DSC
file.

**Breaking conditions**: Affects AArch64 (ARM) platforms and out-of-tree modules that consumed `ArmExceptionLib`,
`DefaultExceptionHandlerLib`, or the `DefaultExceptionHandler()` API.

**Earliest removal**: Already removed in this change. The old code was removed in the same PR with no compatibility window.

##### Breaking Change: PrePiLib FfsFindSectionDataWithHook and FfsProcessFvFile gain new parameters

- **Status**: Removed
- **Tracking Issue**: N/A (merged before the breaking change process took effect)
- **Deprecation Issue**: N/A
- **Removal Issue**: N/A
- **Pull Request**: [tianocore/edk2#12672](https://github.com/tianocore/edk2/pull/12672)
- **Type**: Source-Level (Removal) - API signature change

**What changed**: `EmbeddedPkg` `PrePiLib` API signatures changed to improve FV2/FV3 HOB handling.
`FfsFindSectionDataWithHook()` gained an `AuthenticationStatus` output parameter and `FfsProcessFvFile()` gained a
`ParentVolumeHandle` parameter. In addition, `PrePi.h` dropped duplicate HOB definitions in favor of `HobLib.h`.

**What is removed**: The previous `FfsFindSectionDataWithHook()` and `FfsProcessFvFile()` function signatures.

**Why it changed**: To correctly produce FV3 HOBs (which supersede FV2 HOBs) for extracted FVs and to set the FV2 HOB
`FvName` to the parent FV name so DXE does not re-extract already-extracted FVs (a performance hit of approximately one
second on some platforms). Producing the FV3 HOB requires the authentication status from the GUIDed extraction, and
correct FV2 HOB production requires the parent FV handle.

**What replaces it**: The same functions with the new signatures.

**How to migrate**: Update callers of `FfsFindSectionDataWithHook()` to pass the new `AuthenticationStatus` argument
(pass `NULL` to retain existing behavior, or a `UINT32 *` to receive the status). Update callers of
`FfsProcessFvFile()` to pass the `ParentVolumeHandle`.

**Breaking conditions**: Affects modules that call `PrePiLib`'s `FfsFindSectionDataWithHook()` or `FfsProcessFvFile()`
(for example, `EmbeddedPkg` and `OvmfPkg` peiless startup consumers).

**Earliest removal**: Already removed in this change. The old signatures were replaced in the same PR with no
compatibility window.

##### Breaking Change: BaseRiscV64CpuTimerLib renamed and split into SEC and DXE TimerLib instances

- **Status**: Removed
- **Tracking Issue**: N/A (merged before the breaking change process took effect)
- **Deprecation Issue**: N/A
- **Removal Issue**: N/A
- **Pull Request**: [tianocore/edk2#12210](https://github.com/tianocore/edk2/pull/12210)
- **Type**: Source-Level (Removal) - Library class restructure

**What changed**: The `UefiCpuPkg` `BaseRiscV64CpuTimerLib` was renamed to `RiscV64CpuTimerLib` and split into two
instances: `RiscV64CpuTimerSecLib.inf` (`MODULE_TYPE` `SEC`, for SEC and PEI, no constructor) and
`RiscV64CpuTimerDxeLib.inf` (for `DXE_CORE`, `DXE_DRIVER`, and other DXE-phase modules, which retains the constructor).
The old `UefiCpuPkg/Library/BaseRiscV64CpuTimerLib/BaseRiscV64CpuTimerLib.inf` path was removed.

**What is removed**: The `BaseRiscV64CpuTimerLib` library instance and its INF path.

**Why it changed**: The library constructor calls `GetPerformanceCounterProperties()`, which requires the HOB list. In
the SEC and PEI phases the HOB list may not yet be available, causing a crash. Splitting the instances runs the
constructor only in the DXE instance.

**What replaces it**: The phase-specific instances `RiscV64CpuTimerSecLib.inf` (SEC and PEI) and
`RiscV64CpuTimerDxeLib.inf` (DXE).

**How to migrate**: Update platform DSC `TimerLib` mappings that referenced
`UefiCpuPkg/Library/BaseRiscV64CpuTimerLib/BaseRiscV64CpuTimerLib.inf`. Map `TimerLib` to `RiscV64CpuTimerSecLib.inf`
for SEC and PEI modules and to `RiscV64CpuTimerDxeLib.inf` for DXE modules.

**Breaking conditions**: Affects RISC-V (RISCV64) platforms that consume the RISC-V CPU timer library.

**Earliest removal**: Already removed in this change. The old INF path was removed in the same PR with no compatibility
window.

##### Breaking Change: TPM2 helper functions moved to new Tpm2HelpLib library class

- **Status**: Deprecation Active
- **Tracking Issue**: [tianocore/edk2#12797](https://github.com/tianocore/edk2/issues/12797)
- **Deprecation Issue**: [tianocore/edk2#12799](https://github.com/tianocore/edk2/issues/12799)
- **Pull Request**: [tianocore/edk2#11634](https://github.com/tianocore/edk2/pull/11634)
- **Type**: Source-Level (Non-removal) - Library class dependency addition (single expected instance)

**What changed**: The TPM2 helper functions in `Tpm2Help.c` were decoupled from `Tpm2CommandLib` into a new standalone
`SecurityPkg` library class, `Tpm2HelpLib`. This allows using the helpers without pulling in `Tpm2CommandLib` and
`Tpm2DeviceLib`, which are tied to TPM communication. In-tree modules (for example, `HashLibBaseCryptoRouter`,
`PeilessSecMeasureLib`, and `TdTcg2Dxe`) were updated to consume `Tpm2HelpLib`.

**Library class dependency case**: Single expected instance. `SecurityPkg` provides the single recommended instance at
`SecurityPkg/Library/Tpm2HelpLib/Tpm2HelpLib.inf`, so migration is a DSC library class mapping.

**Why it changed**: Some callers need the helper functions without TPM communication dependencies. Examples include
generating a HOB for pre-DXE measurements and the SEC phase, where there is no `Tpm2DeviceLib`.

**What replaces it**: The `Tpm2HelpLib` library class. The helper functions remaining in `Tpm2CommandLib`'s
`Tpm2Help.c` are now deprecated wrappers that delegate to `Tpm2HelpLib`.

**How to migrate**: Platforms building modules that now depend on `Tpm2HelpLib` must add a mapping in their DSC
(`Tpm2HelpLib|SecurityPkg/Library/Tpm2HelpLib/Tpm2HelpLib.inf`) or the build fails with an unresolved library class. For
code, add `Tpm2HelpLib` to the module INF and include the header, then update calls to the deprecated `Tpm2Help.c`
wrappers in `Tpm2CommandLib` to use the `Tpm2HelpLib` versions.

**Earliest removal**: The deprecated `Tpm2CommandLib` `Tpm2Help.c` wrappers may be removed in a future stable tag. A
removal stable tag has not been scheduled at this time.

> Note: GitHub issues were created to track edk2-platforms following migration instructions.
>
> - [Platform/ARM: Switch to Tpm2HelpLib](https://github.com/tianocore/edk2-platforms/issues/994)
> - [Platform/MinPlatformPkg: Switch to Tpm2HelpLib](https://github.com/tianocore/edk2-platforms/issues/995)
> - [Silicon/Ampere/AmpereAltraPkg: Switch to Tpm2HelpLib](https://github.com/tianocore/edk2-platforms/issues/996)

#### edk2-stable202608: Changes without Removal

##### Breaking Change: New GptLib library class dependency

- **Status**: Announced
- **Tracking Issue**: [tianocore/edk2#12808](https://github.com/tianocore/edk2/issues/12808)
- **Pull Request**: [tianocore/edk2#12745](https://github.com/tianocore/edk2/pull/12745)

**Type**: Source-Level (Non-removal) - Library class dependency addition
(single expected instance)

**What changed**: PartitionDxe, DxeTpm2MeasureBootLib and
DxeTpmMeasureBootLib gained a required dependency on the new GptLib library
class declared in MdeModulePkg. Platforms that build any of these modules
must resolve GptLib in their DSC or the build fails with an unresolved
library class.

**Why it changed**: As reported in CVE-2024-13745, DxeTpm2MeasureBootLib
could measure a GPT partition table that differs from the one parsed and
used by PartitionDxe, because the two components carried independent GPT
parsing logic. GptLib consolidates GPT parsing and validation so the
partition table measured into PCR[5] is validated by the same logic the
firmware uses.

**What replaces it**: Nothing is removed. A single canonical GptLib
instance is provided in-tree (MdeModulePkg/Library/GptLib/GptLib.inf).

**How to migrate**: Add the following mapping to the platform DSC
[LibraryClasses] section:

  GptLib|MdeModulePkg/Library/GptLib/GptLib.inf

##### Breaking Change: New Tcg2PhysicalPresencePromptLib library class dependency

- **Status**: Announced
- **Tracking Issue**: [tianocore/edk2#TBD](https://github.com/tianocore/edk2/issues/12832)
- **Pull Request**: [tianocore/edk2#12820](https://github.com/tianocore/edk2/pull/12820)
- **Type**: Source-Level (Non-removal) - Library class dependency addition (platform-implemented)

**What changed**: `SecurityPkg` `DxeTcg2PhysicalPresenceLib` gained a required dependency on the new
`Tcg2PhysicalPresencePromptLib` library class declared in `SecurityPkg/SecurityPkg.dec`. Platforms
that build `DxeTcg2PhysicalPresenceLib` must resolve `Tcg2PhysicalPresencePromptLib` in their DSC or
the build fails with an unresolved library class.

**Why it changed**: Previously, `DxeTcg2PhysicalPresenceLib` printed the Physical Presence confirmation prompt
directly to the console, giving platforms no clean way to substitute a platform-specific user-interaction mechanism.
Extracting the prompt behind a library class lets platforms provide their own prompt implementation without patching
`DxeTcg2PhysicalPresenceLib` and keeps the TPM 2.0 Physical Presence flow decoupled from any specific UI.

**What replaces it**: Nothing is removed. `DxeTcg2PhysicalPresenceLib` now calls into the
`Tcg2PhysicalPresencePromptLib` interface, and `SecurityPkg` provides the console-based default instance for platforms
that do not implement their own.

**How to migrate**: Platforms building `DxeTcg2PhysicalPresenceLib` must add a `Tcg2PhysicalPresencePromptLib` mapping
to their platform DSC `[LibraryClasses]` section. To keep the existing behavior, map to the in-tree console instance:

  Tcg2PhysicalPresencePromptLib|SecurityPkg/Library/Tcg2PhysicalPresencePromptLib/Tcg2PhysicalPresencePromptLibConsole.inf

Platforms that want a custom prompt UI can instead provide their own instance implementing the
`Tcg2PhysicalPresencePromptLib` interface declared in
`SecurityPkg/Include/Library/Tcg2PhysicalPresencePromptLib.h` and map the library class to that instance in their DSC.

**Breaking conditions**: Affects platforms and out-of-tree modules that build `SecurityPkg`'s
`DxeTcg2PhysicalPresenceLib` (`Tcg2PhysicalPresenceLib|SecurityPkg/Library/DxeTcg2PhysicalPresenceLib/DxeTcg2PhysicalPresenceLib.inf`).
Platforms that do not consume `DxeTcg2PhysicalPresenceLib` are unaffected.

### edk2-stable202608: Behavioral Breaking Changes

None

### edk2-stable202608: Build-System Breaking Changes

#### Breaking Change: GenFv ForceRebase now honors a per-module Xip flag

- **Status**: Removed
- **Tracking Issue**: N/A (merged before the breaking change process took effect)
- **Deprecation Issue**: N/A
- **Removal Issue**: N/A
- **Pull Request**: [tianocore/edk2#12551](https://github.com/tianocore/edk2/pull/12551)
- **Type**: Build-System - DSC/INF/DEC syntax change and BaseTools change

**What changed**: Previously the `GenFv` rebase feature (`ForceRebase=1`, that is `FvForceRebase=TRUE`) was
all-or-nothing: it rebased every eligible FFS file in the firmware volume to the FV base address, with no way to
selectively rebase only XIP modules. A new `Xip=TRUE/FALSE` keyword was added to the FDF `[Rule]` section PE32/TE
section syntax so specific module types can be tagged for XIP rebase.

```text
[Rule.Common.PEI_CORE]
  FILE PEI_CORE = $(NAMED_GUID) {
    PE32     PE32   Align=Auto   Xip=TRUE   $(INF_OUTPUT)/$(MODULE_NAME).efi
  }
```

When `ForceRebase=1`, `GenFv` now rebases only modules whose type is tagged `Xip=TRUE`; a module type with no `Xip`
keyword defaults to not being rebased. The eligible file types considered for rebase are `SECURITY_CORE`, `PEI_CORE`,
`PEIM`, `COMBINED_PEIM_DRIVER`, `DRIVER`, and `DXE_CORE`. Per-module (rather than per-type) control is available by
defining named `XIP`/`NOXIP` rules and selecting them with `RuleOverride` in the `[FV]` section:

```text
[Rule.Common.PEIM.XIP]
  FILE PEIM = $(NAMED_GUID) {
    PE32     PE32   Align=Auto   Xip=TRUE   $(INF_OUTPUT)/$(MODULE_NAME).efi
  }

[Rule.Common.PEIM.NOXIP]
  FILE PEIM = $(NAMED_GUID) {
    PE32     PE32   Align=Auto              $(INF_OUTPUT)/$(MODULE_NAME).efi
  }

[FV.PEIFV]
  INF RuleOverride=XIP    MdeModulePkg/Core/Pei/PeiMain.inf
  INF RuleOverride=NOXIP  SomePkg/SomePeim/SomePeim.inf
```

**`FvForceRebase` rebase decision table**

| FvForceRebase | FvBaseAddress | Xip in any Rule | Result |
| :---: | :---: | :---: | :--- |
| `TRUE` | any | No files have `Xip=TRUE` | Rebase ALL eligible files (legacy) |
| `TRUE` | any | At least one file has `Xip=TRUE` | Rebase ONLY files with `Xip=TRUE` |
| `FALSE` | any | any | No rebase |
| not specified | != 0 | any | Rebase ALL eligible files (legacy) |
| not specified | == 0 or not specified | any | No rebase |

**Detailed changes**: The pull request description has a detailed explanation of the change and its motivation that
readers may find useful: [tianocore/edk2#12551](https://github.com/tianocore/edk2/pull/12551).

**Why it changed**: Only XIP (execute-in-place) modules (for example, `PEI_CORE` and `PEIM`) need PE32 address fixups to
their flash location. Rebasing non-XIP modules (for example, `DXE_CORE` and `DRIVER`) is unnecessary and can cause
issues. This provides finer-grained control than the all-or-nothing `ForceRebase`.

**What replaces it**: The `Xip` keyword in FDF `[Rule]` sections used together with `ForceRebase`.

**How to migrate**: The selective rebase only activates for an FV once at least one of its `[Rule]` sections uses
`Xip=TRUE`. Platforms that relied on `ForceRebase=1` rebasing all eligible modules and do not use `Xip=TRUE` anywhere
in the FV are unaffected. Platforms adopting selective rebase must add `Xip=TRUE` to the relevant `[Rule]` sections
(for example, the `PEI_CORE` and `PEIM` rules) so those modules continue to be rebased. Module types without
`Xip=TRUE` will not be rebased once any rule in the FV uses `Xip=TRUE`. For per-module rather than per-type control,
define named `XIP`/`NOXIP` rules and select them with `RuleOverride`.

**Breaking conditions**: The new `Xip` filter only applies when `ForceRebase=1` (`FvForceRebase=TRUE`) **and** at
least one FFS file in the FV is produced by a `[Rule]` section with `Xip=TRUE`. If no rule in the FV uses
`Xip=TRUE`, `ForceRebase=1` continues to rebase all eligible files, matching pre-#12551 behavior. The default
behavior is unchanged: when `ForceRebase` is unspecified with a non-zero FV base address, all eligible files are still
rebased unconditionally and the `Xip` keyword is not consulted. When `ForceRebase=0`, nothing is rebased regardless of
`Xip`.

**Earliest removal**: Already in effect in this change. The previous "rebase all" behavior was replaced in the same PR
with no compatibility window.

> Note: [tianocore/edk2#12807](https://github.com/tianocore/edk2/pull/12807) fixed a backward-compatibility
> regression introduced by this change, in which `FvForceRebase=TRUE` stopped rebasing any files in an FV when no
> `[Rule]` section in that FV specified `Xip=TRUE`. The fix tracks the count of `Xip=TRUE` files per FV and only
> enables the selective rebase logic when that count is greater than zero. Otherwise the legacy "rebase all" behavior
> is preserved. The **Breaking conditions** and **How to migrate** guidance above reflect the behavior after this
> fix.

#### Breaking Change: Visual Studio 2015 and 2017 toolchain support removed

- **Status**: Removed
- **Tracking Issue**: N/A (merged before the breaking change process took effect)
- **Deprecation Issue**: N/A
- **Removal Issue**: N/A
- **Pull Request**: [tianocore/edk2#12683](https://github.com/tianocore/edk2/pull/12683)
- **Type**: Build-System - Tool version requirement

**What changed**: Support for the `VS2015` and `VS2017` toolchains was removed from the repository. This removed the
`VS2015` and `VS2017` toolchain definitions from `BaseTools/Conf/tools_def.template`, the associated environment setup
logic in `toolsetup.bat`, `set_vsprefix_envs.bat`, `get_vsvars.bat`, and `edksetup.bat`, the `VS2017` configuration in
the `WindowsVsToolChain` build plugin, the `VS2015`-specific `CryptoPkg` compiler flags, the `EmulatorPkg` `VS2017`
Visual Studio solution, and the unused `ShowEnvironment.bat` and `SetVisualStudio.bat` helper scripts. The oldest
supported Visual Studio toolchain is now `VS2019`.

**What is removed**: The `VS2015` and `VS2017` toolchain definitions and their supporting scripts and build options.

**Why it changed**: To reduce maintenance burden and align on newer, supported toolchains. Visual Studio 2015
mainstream support ended on October 13, 2020 and extended support ended on October 14, 2025. Visual Studio 2017 is past
its mainstream support end date.

**What replaces it**: The `VS2019`, `VS2022`, and `VS2026` toolchains.

**How to migrate**: Developers building locally with the `VS2015` or `VS2017` toolchain must move to a newer Visual
Studio version (`VS2019` is the next supported version).

**Breaking conditions**: Only affects Windows developers and CI environments that build with the `VS2015` or `VS2017`
toolchain.

**Earliest removal**: Already removed in this change. The toolchains were removed in the same PR with no compatibility
window.
