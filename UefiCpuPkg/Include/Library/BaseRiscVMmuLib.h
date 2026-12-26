/** @file

  Copyright (c) 2015 - 2016, Linaro Ltd. All rights reserved.<BR>
  Copyright (c) 2023, Ventana Micro Systems Inc. All Rights Reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#pragma once

/**
  Determine if the MMU enabled or not.

  @retval TRUE  The MMU already enabled.
  @retval FALSE The MMU not enabled.

**/
BOOLEAN
EFIAPI
RiscVMmuEnabled (
  VOID
  );

/**
  The API to flush all local TLBs.

**/
VOID
EFIAPI
RiscVLocalTlbFlushAll (
  VOID
  );

/**
  The API to flush local TLB at a virtual address.

  @param  VirtAddr  The virtual address.

**/
VOID
EFIAPI
RiscVLocalTlbFlush (
  UINTN  VirtAddr
  );

/**
  The API to set a GCD attribute on an memory region.

  If AttributeMask is 0, the region gets exactly the attributes in Attributes,
  and is mapped if it was not mapped before.

  Otherwise AttributeMask selects the memory permission attributes
  (EFI_MEMORY_RP/RO/XP) to update. Each page keeps its other attributes, and
  all attributes in Attributes must appear in AttributeMask as well.

  @param  BaseAddress             The base address of the region.
  @param  Length                  The length of the region.
  @param  Attributes              The GCD attributes.
  @param  AttributeMask           The memory permission attributes to update,
                                  or 0 to replace all attributes.

  @retval EFI_INVALID_PARAMETER   The BaseAddress or Length was not valid.
                                  Invalid combination of Attributes and
                                  AttributeMask.
  @retval EFI_UNSUPPORTED         AttributeMask is not 0, and part of the
                                  region is not mapped.
  @retval EFI_OUT_OF_RESOURCES    Not enough resource.
  @retval EFI_SUCCESS             The operation succesfully.

**/
EFI_STATUS
EFIAPI
RiscVSetMemoryAttributes (
  IN EFI_PHYSICAL_ADDRESS  BaseAddress,
  IN UINT64                Length,
  IN UINT64                Attributes,
  IN UINT64                AttributeMask
  );

/**
  The API to get the GCD memory permission attributes of a memory region.

  @param  BaseAddress             The base address of the region.
  @param  Length                  The length of the region.
  @param  Attributes              The memory permission attributes
                                  (EFI_MEMORY_RP/RO/XP) of the region.

  @retval EFI_INVALID_PARAMETER   The BaseAddress or Length was not valid.
                                  Attributes is NULL.
  @retval EFI_NO_MAPPING          Part of the region is not mapped, or its
                                  pages do not all have the same attributes.
  @retval EFI_SUCCESS             The operation completed successfully.

**/
EFI_STATUS
EFIAPI
RiscVGetMemoryAttributes (
  IN  EFI_PHYSICAL_ADDRESS  BaseAddress,
  IN  UINT64                Length,
  OUT UINT64                *Attributes
  );

/**
  The API to configure and enable RISC-V MMU with the highest mode supported.

  @retval EFI_OUT_OF_RESOURCES    Not enough resource.
  @retval EFI_SUCCESS             The operation succesfully.

**/
EFI_STATUS
EFIAPI
RiscVConfigureMmu (
  VOID
  );
