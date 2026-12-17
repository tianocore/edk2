/** @file
  OVMF Platform definitions

  Copyright (C) 2015, Red Hat, Inc.
  Copyright (c) 2014, Gabriel L. Somlo <somlo@cmu.edu>

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#pragma once

#include <Library/PciLib.h>
#include <IndustryStandard/Pci22.h>
#include <IndustryStandard/Q35MchIch9.h>
#include <IndustryStandard/I440FxPiix4.h>
#include <IndustryStandard/Bhyve.h>
#include <IndustryStandard/Microvm.h>
#include <IndustryStandard/CloudHv.h>
#include <IndustryStandard/Alioth.h>

typedef enum {
  OvmfPlatformUnknown     = 0,
  OvmfPlatformQemuI440fx  = 1,
  OvmfPlatformQemuQ35     = 2,
  OvmfPlatformQemuMicrovm = 3,
  OvmfPlatformCloudHv     = 4,
  OvmfPlatformXen         = 5,
  OvmfPlatformBhyve       = 6,
  OvmfPlatformAlioth      = 7,
} OVMF_PLATFORM_ID;

//
// OVMF Host Bridge VID and DID Addresses
//
#define OVMF_HOSTBRIDGE_VID \
  PCI_LIB_ADDRESS (0, 0, 0, PCI_VENDOR_ID_OFFSET)

#define OVMF_HOSTBRIDGE_DID \
  PCI_LIB_ADDRESS (0, 0, 0, PCI_DEVICE_ID_OFFSET)

//
// Values we program into the PM base address registers
//
#define PIIX4_PMBA_VALUE   0xB000
#define ICH9_PMBASE_VALUE  0x0600

//
// Common bits in same-purpose registers
//
#define PMBA_RTE  BIT0

//
// Common IO ports relative to the Power Management Base Address
//
#define ACPI_TIMER_OFFSET  0x8
