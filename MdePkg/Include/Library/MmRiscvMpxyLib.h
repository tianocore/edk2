/** @file
  RISC-V SBI MPXY transport for the Standalone MM core.

  DXE clients use DxeRiscvMpxyLib instead. This interface has no
  dependency on UEFI boot services or virtual-address-change events.

  This library instance supports a single-hart Standalone MM domain.
  All MPXY operations must be performed on the hart that registered
  the shared memory.

  Copyright (c) 2026, American Megatrends International LLC.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#pragma once

#include <Uefi.h>

/**
  Allocate and register MPXY shared memory for the MM domain.

  @retval EFI_SUCCESS           Shared memory is ready for use.
  @retval EFI_BAD_BUFFER_SIZE   The required shared memory size is invalid.
  @retval EFI_OUT_OF_RESOURCES  Shared memory could not be allocated.
  @retval Others                An SBI operation failed.
**/
EFI_STATUS
EFIAPI
MmMpxyInitialize (
  VOID
  );

/**
  Verify the RPMI protocol and service group of an MM channel.

  @param[in] ChannelId       MPXY channel owned by this MM domain.
  @param[in] ServiceGroupId  Expected RPMI service group.

  @retval EFI_SUCCESS      The channel supports the requested service group.
  @retval EFI_NOT_READY    MPXY shared memory is not initialized.
  @retval EFI_UNSUPPORTED  The channel attributes are incompatible.
  @retval Others           An SBI operation failed.
**/
EFI_STATUS
EFIAPI
MmMpxyCheckRpmiChannel (
  IN UINTN   ChannelId,
  IN UINT32  ServiceGroupId
  );

/**
  Send a request through the MM domain's MPXY shared memory.

  @param[in]     ChannelId       MPXY channel owned by this MM domain.
  @param[in]     MessageId       Service-specific message identifier.
  @param[in]     Message         Request data, optional when MessageSize is zero.
  @param[in]     MessageSize     Request size in bytes.
  @param[out]    Response        Response buffer.
  @param[in,out] ResponseSize    Buffer capacity on entry, actual size on return.

  @retval EFI_SUCCESS            The response was copied to the caller.
  @retval EFI_INVALID_PARAMETER  A required buffer or size pointer is NULL.
  @retval EFI_NOT_READY          MPXY shared memory is not initialized.
  @retval EFI_BAD_BUFFER_SIZE    The request or response does not fit.
  @retval Others                 An SBI operation failed.
**/
EFI_STATUS
EFIAPI
MmMpxySendMessage (
  IN UINTN       ChannelId,
  IN UINTN       MessageId,
  IN CONST VOID  *Message OPTIONAL,
  IN UINTN       MessageSize,
  OUT VOID       *Response,
  IN OUT UINTN   *ResponseSize
  );
