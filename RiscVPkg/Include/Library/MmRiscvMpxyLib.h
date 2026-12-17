/** @file
  SBI MPXY transport for the Standalone MM core.

  DXE clients use MdePkg's DxeRiscvMpxyLib instead. This interface has no
  dependency on UEFI boot services or virtual-address-change events.

  Copyright (c) 2026, American Megatrends International LLC.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#ifndef MM_RISCV_MPXY_LIB_H_
#define MM_RISCV_MPXY_LIB_H_

#include <Uefi.h>

EFI_STATUS
EFIAPI
MmMpxyInitialize (
  VOID
  );

/** Verify the RPMI protocol/version and service group of an MM-owned channel. **/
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
**/
EFI_STATUS
EFIAPI
MmMpxySendMessage (
  IN UINTN      ChannelId,
  IN UINTN      MessageId,
  IN CONST VOID *Message OPTIONAL,
  IN UINTN      MessageSize,
  OUT VOID      *Response,
  IN OUT UINTN  *ResponseSize
  );

#endif
