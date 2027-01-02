## @file
# DynamicTablesPkg DSC file used to build host-based unit tests.
#
# Copyright (c) 2025, NVIDIA CORPORATION & AFFILIATES. All rights reserved. <BR>
# Copyright (c) 2019 - 2020, Intel Corporation. All rights reserved.<BR>
# Copyright (C) 2025 Advanced Micro Devices, Inc. All rights reserved.
# Copyright (C) Microsoft Corporation.
# SPDX-License-Identifier: BSD-2-Clause-Patent
#
##

[Defines]
  PLATFORM_NAME           = DynamicTablesPkgHostTest
  PLATFORM_GUID           = 47c66bc0-e9ad-4d83-ae31-945eb128beee
  PLATFORM_VERSION        = 0.1
  DSC_SPECIFICATION       = 0x00010005
  OUTPUT_DIRECTORY        = Build/DynamicTablesPkg/HostTest
  SUPPORTED_ARCHITECTURES = X64|AARCH64
  BUILD_TARGETS           = NOOPT
  SKUID_IDENTIFIER        = DEFAULT

!include UnitTestFrameworkPkg/UnitTestFrameworkPkgHost.dsc.inc

[LibraryClasses]
  AcpiHelperLib|DynamicTablesPkg/Library/Common/AcpiHelperLib/AcpiHelperLib.inf
  AcpiLib|EmbeddedPkg/Library/AcpiLib/AcpiLib.inf
  AmlGoogleTestLib|DynamicTablesPkg/Test/Library/GoogleTest/AmlGoogleTestLib/AmlGoogleTestLib.inf
  AmlLib|DynamicTablesPkg/Library/Common/AmlLib/AmlLib.inf
  CmObjHelperLib|DynamicTablesPkg/Library/Common/CmObjHelperLib/CmObjHelperLib.inf
  MetadataHandlerLib|DynamicTablesPkg/Library/Common/MetadataHandlerLib/MetadataHandlerLib.inf
  MetadataObjLib|DynamicTablesPkg/Library/Common/MetadataObjLib/MetadataObjLib.inf
  SsdtPcieSupportLib|DynamicTablesPkg/Library/Common/SsdtPcieSupportLib/SsdtPcieSupportLib.inf
  SmbiosStringTableLib|DynamicTablesPkg/Library/Common/SmbiosStringTableLib/SmbiosStringTableLib.inf
  SsdtSerialPortFixupLib|DynamicTablesPkg/Library/Common/SsdtSerialPortFixupLib/SsdtSerialPortFixupLib.inf
  TableHelperLib|DynamicTablesPkg/Library/Common/TableHelperLib/TableHelperLib.inf

[Components]
  DynamicTablesPkg/Library/Common/CmObjHelperLib/CmObjHelperLib.inf
  DynamicTablesPkg/Library/Common/MetadataHandlerLib/MetadataHandlerLib.inf
  DynamicTablesPkg/Library/Common/MetadataObjLib/MetadataObjLib.inf
  DynamicTablesPkg/Test/Library/GoogleTest/AmlGoogleTestLib/AmlGoogleTestLib.inf

  DynamicTablesPkg/Library/Acpi/Common/AcpiDbg2Lib/GoogleTest/Dbg2GeneratorGoogleTest.inf {
    <LibraryClasses>
      NULL|DynamicTablesPkg/Library/Acpi/Common/AcpiDbg2Lib/AcpiDbg2LibHostTest.inf
  }
  DynamicTablesPkg/Library/Acpi/Common/AcpiCedtLib/GoogleTest/CedtGeneratorGoogleTest.inf {
    <LibraryClasses>
      NULL|DynamicTablesPkg/Library/Acpi/Common/AcpiCedtLib/AcpiCedtLib.inf
  }
  DynamicTablesPkg/Library/Acpi/Common/AcpiHmatLib/GoogleTest/HmatGeneratorGoogleTest.inf {
    <LibraryClasses>
      NULL|DynamicTablesPkg/Library/Acpi/Common/AcpiHmatLib/AcpiHmatLib.inf
  }
  DynamicTablesPkg/Library/Acpi/Common/AcpiSsdtPcieLib/GoogleTest/SsdtPcieGeneratorGoogleTest.inf {
    <LibraryClasses>
      NULL|DynamicTablesPkg/Library/Acpi/Common/AcpiSsdtPcieLib/SsdtPcieLib.inf
  }
  DynamicTablesPkg/Library/Acpi/RiscV/AcpiRimtLibRiscV/GoogleTest/RimtGeneratorGoogleTest.inf {
    <LibraryClasses>
      NULL|DynamicTablesPkg/Library/Acpi/RiscV/AcpiRimtLibRiscV/AcpiRimtLibRiscV.inf
  }
  DynamicTablesPkg/Library/Acpi/RiscV/AcpiSsdtRiscVIommuLib/GoogleTest/SsdtRiscVIommuGeneratorGoogleTest.inf {
    <LibraryClasses>
      NULL|DynamicTablesPkg/Library/Acpi/RiscV/AcpiSsdtRiscVIommuLib/AcpiSsdtRiscVIommuLib.inf
  }
  DynamicTablesPkg/Library/Smbios/SmbiosType4Lib/GoogleTest/SmbiosType4GeneratorGoogleTest.inf {
    <LibraryClasses>
      NULL|DynamicTablesPkg/Library/Smbios/SmbiosType4Lib/SmbiosType4Lib.inf
  }
