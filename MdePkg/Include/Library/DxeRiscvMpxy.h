/** @file
  This module implements functions used by MPXY clients.

  MPXY shared-memory registration is per hart, while this library has one
  recovery context. The library serializes concurrent API calls. After a
  shared-memory restore fails, recovery must run on the hart that registered
  the transfer buffer.

  @par Glossary:
    - MPXY - Message Proxy extension in the RISC-V SBI specification

  Copyright (c) 2026, Qualcomm Technologies, Inc.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#pragma once

#include <Uefi.h>

typedef enum {
  MpxyChanAttrProtId,
  MpxyChanAttrProtVersion,
  MpxyChanAttrMsgDataMaxLen,
  MpxyChanAttrMsgSendTimeout,
  MpxyChanAttrMsgCompletionTimeout,
  MpxyChanAttrChannelCapability,
  MpxyChanAttrSseEventId,
  MpxyChanAttrMsiControl,
  MpxyChanAttrMsiAddrLow,
  MpxyChanAttrMsiAddrHigh,
  MpxyChanAttrMsiData,
  MpxyChanAttrEventStateControl,
  MpxyChanAttrMax
} MPXY_CHAN_ATTR;

#define MPXY_MSG_PROTO_ATTR_START  0x80000000
#define MPXY_MSG_PROTO_ATTR_END    0xffffffff

/**
  Initialize the MPXY library

  @retval  EFI_SUCCESS            Library is successfully initialized.
  @retval  EFI_ALREADY_STARTED    Library is already initialized.
  @retval  EFI_OUT_OF_RESOURCES   Not enough memory to allocate.
**/
RETURN_STATUS
EFIAPI
SbiMpxyLibInit (
  VOID
  );

/**
  Deinitialize the MPXY library before ExitBootServices().

  The library serializes concurrent API calls. A failed shared-memory restore
  must be recovered on the hart that registered the buffer. Resources remain
  allocated if restoration or event closure fails. Close all channels before
  deinit.

  @retval EFI_SUCCESS            Resources were released, or already absent.
  @retval EFI_NOT_READY          A shared-memory transfer is active.
  @retval EFI_ACCESS_DENIED      Open channel contexts still need the library.
  @retval EFI_INVALID_PARAMETER  SBI parameters or the event handle are invalid.
  @retval EFI_LOAD_ERROR         SBI rejected the previous shared-memory address.
  @retval EFI_DEVICE_ERROR       SBI restoration failed; resources are retained.
  @return Any other EFI error translated from the SBI SET_SHMEM result.
**/
RETURN_STATUS
EFIAPI
SbiMpxyLibDeinit (
  VOID
  );

/**
  Get the list of channels available on MPXY.

  @param[in] StartIndex - Index to start reading from. Initially it will be zero,
             after subsequent reads, it will be the last index read + 1.
  @param[out] List of the channels available.
  @param[out] Number of channels remaining.
  @param[out] Number of channels returned in this read.

  @retval EFI_SUCCESS   If list of channels was obtained successfully.
**/
EFI_STATUS
EFIAPI
SbiMpxyGetChannelList (
  IN  UINTN  StartIndex,
  OUT UINTN  *ChannelList,
  OUT UINTN  *Remaining,
  OUT UINTN  *Returned
  );

/**
  Read the attributes (both base and protocol specific) of a channel

  @param[in] Channel for which attributes are to be read
  @param[in] The base attribute ID
  @param[in] Number of attributes to be read
  @param[out] Attributes read from channel from base attributes Id

  @retval EFI_SUCCESS If the attributes were read successfully
**/

EFI_STATUS
EFIAPI
SbiMpxyReadChannelAttrs (
  IN UINTN    ChannelId,
  IN UINT32   BaseAttrId,
  IN UINT32   NrAttrs,
  OUT UINT32  *Attrs
  );

/**
  Open specified MPXY channel for communication. It will allocate the shared
  memory or resize the previous one if required.

  @param[in] ChannelId  The channel to be initialized
  @retval EFI_SUCCESS   If the allocation or resize of shared memory was
                        successfully done.
**/
EFI_STATUS
EFIAPI
SbiMpxyChannelOpen (
  IN UINTN  ChannelId
  );

/**
  Close the specified MPXY channel.

  @param[in] ChannelId  The channel to be uninitialized
  @retval EFI_SUCCESS   If the allocation or resize of shared memory was
                        successfully done.
**/
EFI_STATUS
EFIAPI
SbiMpxyChannelClose (
  IN UINTN  ChannelId
  );

/**
  Send a message with response over Mpxy.

  @param[in] ChannelId       The Channel on which message would be sent
  @param[in] MessageId       Message protocol specific message identification
  @param[in] MessageDataLen  Length of the message to be sent
  @param[in] Message         Pointer to buffer containing message
  @param[in] Response        Pointer to buffer to which response should be written
  @param[in] ResponseLen     Pointer where the size of response should be written

  @retval EFI_SUCCESS    The shared memory was disabled
  @retval Other          Some error occurred during the operation.
**/
EFI_STATUS
EFIAPI
SbiMpxySendMessage (
  IN UINTN   ChannelId,
  IN UINTN   MessageId,
  IN VOID    *Message,
  IN UINTN   MessageDataLen,
  OUT VOID   *Response,
  OUT UINTN  *ResponseLen
  );
