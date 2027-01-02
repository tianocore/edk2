/** @file
  Query bhyve for information about the virtual platform.

  Copyright (c) 2020, Rebecca Cran <rebecca@bsdio.com>
  Copyright (c) 2008 - 2012, Intel Corporation. All rights reserved.<BR>
  Copyright (C) 2012, Red Hat, Inc.
  Copyright (c) 2014, Pluribus Networks, Inc.

  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#pragma once

/**
  Retrieve the number of vCPUs from bhyve.

  bhyve publishes the count as the "opt/bhyve/hw.ncpu" fw_cfg file when it
  provides the QEMU fw_cfg interface, and as the "hw.ncpu" node of its fwctl
  interface otherwise.

  @param[out] CpuCount  The number of vCPUs.

  @retval RETURN_SUCCESS          CpuCount holds the number of vCPUs.
  @retval RETURN_NOT_FOUND        fw_cfg is available but has no
                                  "opt/bhyve/hw.ncpu" file.
  @retval RETURN_BAD_BUFFER_SIZE  The "opt/bhyve/hw.ncpu" file has an
                                  unexpected size.
  @retval RETURN_UNSUPPORTED      Neither fw_cfg nor fwctl provided the count.
**/
RETURN_STATUS
EFIAPI
BhyveGetCpuCount (
  OUT UINT32  *CpuCount
  );
