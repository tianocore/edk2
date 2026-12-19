/** @file
  NULL implementation of PreDxeEventLib.

  NOTE: This is a NULL implementation. Replace GetPreDxeEvent2List with a
  platform-specific implementation to supply pre-DXE events.

  Copyright (c) Qualcomm Technologies, Inc. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Uefi.h>
#include <Library/PreDxeEventLib.h>

EFI_STATUS
EFIAPI
GetPreDxeEvent2List (
  OUT TcgPcrEvent2Info  **Event2List,
  OUT UINTN             *NumOfEvent2
  )
{
  if ((Event2List == NULL) || (NumOfEvent2 == NULL)) {
    return EFI_INVALID_PARAMETER;
  }

  *Event2List  = NULL;
  *NumOfEvent2 = 0;

  return EFI_SUCCESS;
}
