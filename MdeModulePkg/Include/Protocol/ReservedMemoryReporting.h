/** @file
  Defines the Reserved-Memory Reporting (RMEM) registration protocol.

  Copyright (c) Microsoft Corporation.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#pragma once

#include <Guid/ReservedMemoryReportingTable.h>

#define EDKII_RMEM_REGISTRATION_PROTOCOL_GUID \
  { 0x0cb661d3, 0x3c81, 0x4074, { 0xa6, 0xa8, 0xc9, 0x75, 0x9c, 0xc5, 0x12, 0x07 } }

#define EDKII_RMEM_REGISTRATION_PROTOCOL_REVISION  1

typedef struct _EDKII_RMEM_REGISTRATION_PROTOCOL EDKII_RMEM_REGISTRATION_PROTOCOL;

/**
  Registers a reserved physical-memory range for inclusion in the RMEM ACPI
  table.

  The protocol copies the label before returning. The caller retains ownership
  of the label buffer. Call this function at TPL_NOTIFY or lower.

  @param[in] This      A pointer to the EDKII_RMEM_REGISTRATION_PROTOCOL
                       instance.
  @param[in] Base      The actual physical address of the first byte in the
                       range. This must be aligned to EFI_PAGE_SIZE.
  @param[in] Size      The size of the range in bytes. This must be aligned to
                       EFI_PAGE_SIZE.
  @param[in] Category  The purpose category assigned to the range.
  @param[in] Flags     RMEM entry flags. Unsupported bits must be zero.
  @param[in] Label     A nonempty null-terminated diagnostic label containing
                       only printable ASCII characters (0x20 through 0x7E). The
                       label, including its null terminator, must fit within
                       RMEM_LABEL_MAX_LEN bytes. Therefore, the label may
                       contain at most RMEM_LABEL_MAX_LEN - 1 characters.

  @retval EFI_SUCCESS           The range was registered.
  @retval EFI_INVALID_PARAMETER A parameter, category, flag, or label character
                                is invalid, or the label is NULL or empty.
  @retval EFI_BAD_BUFFER_SIZE   The label and its null terminator do not fit
                                within RMEM_LABEL_MAX_LEN bytes.
  @retval EFI_ACCESS_DENIED     Registration is finalized or the range overlaps
                                an existing entry.
  @retval EFI_OUT_OF_RESOURCES  The registration capacity has been reached.
**/
typedef
EFI_STATUS
(EFIAPI *EDKII_RMEM_ADD_RESERVED_RANGE)(
  IN EDKII_RMEM_REGISTRATION_PROTOCOL  *This,
  IN EFI_PHYSICAL_ADDRESS              Base,
  IN UINT64                            Size,
  IN RMEM_CATEGORY                     Category,
  IN UINT16                            Flags,
  IN CONST CHAR8                       *Label
  );

///
/// Provides the interface used by DXE producers to register reserved-memory
/// ranges with the RMEM ACPI table publisher.
///
struct _EDKII_RMEM_REGISTRATION_PROTOCOL {
  UINT32                           Revision;
  EDKII_RMEM_ADD_RESERVED_RANGE    AddReservedRange;
};

extern EFI_GUID  gEdkiiRmemRegistrationProtocolGuid;
