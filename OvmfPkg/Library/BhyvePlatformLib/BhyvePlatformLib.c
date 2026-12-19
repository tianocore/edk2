/** @file
  Query bhyve for information about the virtual platform.

  Copyright (c) 2020, Rebecca Cran <rebecca@bsdio.com>
  Copyright (c) 2008 - 2012, Intel Corporation. All rights reserved.<BR>
  Copyright (C) 2012, Red Hat, Inc.
  Copyright (c) 2014, Pluribus Networks, Inc.

  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include <Uefi/UefiBaseType.h>
#include <Library/BhyveFwCtlLib.h>
#include <Library/BhyvePlatformLib.h>
#include <Library/QemuFwCfgLib.h>

RETURN_STATUS
EFIAPI
BhyveGetCpuCount (
  OUT UINT32  *CpuCount
  )
{
  FIRMWARE_CONFIG_ITEM  Item;
  UINTN                 Size;

  if (QemuFwCfgIsAvailable ()) {
    if (RETURN_ERROR (QemuFwCfgFindFile ("opt/bhyve/hw.ncpu", &Item, &Size))) {
      return RETURN_NOT_FOUND;
    } else if (Size != sizeof (*CpuCount)) {
      return RETURN_BAD_BUFFER_SIZE;
    }

    QemuFwCfgSelectItem (Item);
    QemuFwCfgReadBytes (Size, CpuCount);

    return RETURN_SUCCESS;
  }

  //
  // QemuFwCfg not available, try BhyveFwCtl.
  //
  Size = sizeof (*CpuCount);
  if (BhyveFwCtlGet ("hw.ncpu", CpuCount, &Size) == RETURN_SUCCESS) {
    return RETURN_SUCCESS;
  }

  return RETURN_UNSUPPORTED;
}
