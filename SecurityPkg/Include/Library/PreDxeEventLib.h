/** @file
  Library interface for retrieving pre-DXE TPM events.

  Copyright (c) Qualcomm Technologies, Inc. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#ifndef PRE_DXE_EVENT_LIB_H_
#define PRE_DXE_EVENT_LIB_H_

#include <Uefi.h>
#include <IndustryStandard/UefiTcgPlatform.h>

typedef struct {
  TCG_PCR_EVENT2_HDR  *Header;
  UINT32               HeaderSize;
  UINT8               *Event;
  UINT32               EventSize;
} TcgPcrEvent2Info;

/**
  Retrieve pre-DXE TPM events.

  Returns a pointer to the library's internal TcgPcrEvent2Info array. The
  Header and Event pointers in TcgPcrEvent2Info must NOT be freed or modified by the caller.

  @param[out] Event2List   On return, set to point at the library's internal
                           TcgPcrEvent2Info array.
  @param[out] NumOfEvent2  On return, the number of TcgPcrEvent2Info in *Event2List.

  @retval EFI_SUCCESS            Events retrieved successfully.
  @retval EFI_UNSUPPORTED        No pre-DXE events available (NULL implementation).
  @retval EFI_INVALID_PARAMETER  Event2List or NumOfEvent2 is NULL.
  @retval EFI_DEVICE_ERROR       The events could not be retrieved.
**/
EFI_STATUS
EFIAPI
GetPreDxeEvent2List (
  OUT TcgPcrEvent2Info  **Event2List,
  OUT UINTN             *NumOfEvent2
  );

#endif // PRE_DXE_EVENT_LIB_H_
