/** @file
  EFI memory attribute protocol for RISC-V.

  Copyright (c) 2026, NextSilicon. All rights reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#include "CpuDxe.h"

/**
  Determine if a request to set or clear memory attributes is valid.

  Attributes must name at least one attribute, as the MMU library takes an
  empty attribute mask as a request to replace all attributes of the region.

  @param  Length      The size in bytes of the memory region.
  @param  Attributes  The bit mask of attributes to set or clear.

  @retval TRUE  The request is valid.
  @retval FALSE Length is zero, or Attributes is empty or contains attributes
                other than EFI_MEMORY_RP, EFI_MEMORY_XP and EFI_MEMORY_RO.

**/
STATIC
BOOLEAN
IsValidAttributeUpdate (
  IN UINT64  Length,
  IN UINT64  Attributes
  )
{
  return (Length != 0) &&
         (Attributes != 0) &&
         ((Attributes & ~(UINT64)EFI_MEMORY_ACCESS_MASK) == 0);
}

/**
  This function retrieves the attributes of the memory region specified by
  BaseAddress and Length. If different attributes are obtained from different
  parts of the memory region, EFI_NO_MAPPING will be returned.

  @param  This              The EFI_MEMORY_ATTRIBUTE_PROTOCOL instance.
  @param  BaseAddress       The physical address that is the start address of
                            a memory region.
  @param  Length            The size in bytes of the memory region.
  @param  Attributes        Pointer to attributes returned.

  @retval EFI_SUCCESS           The attributes got for the memory region.
  @retval EFI_INVALID_PARAMETER Length is zero.
                                Attributes is NULL.
                                BaseAddress or Length is not page aligned.
  @retval EFI_NO_MAPPING        Attributes are not consistent cross the memory
                                region, or part of it is not mapped.

**/
STATIC
EFI_STATUS
EFIAPI
GetMemoryAttributes (
  IN  EFI_MEMORY_ATTRIBUTE_PROTOCOL  *This,
  IN  EFI_PHYSICAL_ADDRESS           BaseAddress,
  IN  UINT64                         Length,
  OUT UINT64                         *Attributes
  )
{
  return RiscVGetMemoryAttributes (BaseAddress, Length, Attributes);
}

/**
  This function set given attributes of the memory region specified by
  BaseAddress and Length.

  @param  This              The EFI_MEMORY_ATTRIBUTE_PROTOCOL instance.
  @param  BaseAddress       The physical address that is the start address of
                            a memory region.
  @param  Length            The size in bytes of the memory region.
  @param  Attributes        The bit mask of attributes to set for the memory
                            region.

  @retval EFI_SUCCESS           The attributes were set for the memory region.
  @retval EFI_INVALID_PARAMETER Length is zero.
                                Attributes is empty or contains attributes
                                other than EFI_MEMORY_RP, EFI_MEMORY_XP and
                                EFI_MEMORY_RO.
                                BaseAddress or Length is not page aligned.
  @retval EFI_UNSUPPORTED       Part of the memory region is not mapped.
  @retval EFI_OUT_OF_RESOURCES  Requested attributes cannot be applied due to
                                lack of system resources.

**/
STATIC
EFI_STATUS
EFIAPI
SetMemoryAttributes (
  IN  EFI_MEMORY_ATTRIBUTE_PROTOCOL  *This,
  IN  EFI_PHYSICAL_ADDRESS           BaseAddress,
  IN  UINT64                         Length,
  IN  UINT64                         Attributes
  )
{
  DEBUG ((
    DEBUG_INFO,
    "%a: BaseAddress == 0x%lx, Length == 0x%lx, Attributes == 0x%lx\n",
    __func__,
    BaseAddress,
    Length,
    Attributes
    ));

  if (!IsValidAttributeUpdate (Length, Attributes)) {
    return EFI_INVALID_PARAMETER;
  }

  return RiscVSetMemoryAttributes (BaseAddress, Length, Attributes, Attributes);
}

/**
  This function clears given attributes of the memory region specified by
  BaseAddress and Length.

  @param  This              The EFI_MEMORY_ATTRIBUTE_PROTOCOL instance.
  @param  BaseAddress       The physical address that is the start address of
                            a memory region.
  @param  Length            The size in bytes of the memory region.
  @param  Attributes        The bit mask of attributes to clear for the memory
                            region.

  @retval EFI_SUCCESS           The attributes were cleared for the memory region.
  @retval EFI_INVALID_PARAMETER Length is zero.
                                Attributes is empty or contains attributes
                                other than EFI_MEMORY_RP, EFI_MEMORY_XP and
                                EFI_MEMORY_RO.
                                BaseAddress or Length is not page aligned.
  @retval EFI_UNSUPPORTED       Part of the memory region is not mapped.
  @retval EFI_OUT_OF_RESOURCES  Requested attributes cannot be applied due to
                                lack of system resources.

**/
STATIC
EFI_STATUS
EFIAPI
ClearMemoryAttributes (
  IN  EFI_MEMORY_ATTRIBUTE_PROTOCOL  *This,
  IN  EFI_PHYSICAL_ADDRESS           BaseAddress,
  IN  UINT64                         Length,
  IN  UINT64                         Attributes
  )
{
  DEBUG ((
    DEBUG_INFO,
    "%a: BaseAddress == 0x%lx, Length == 0x%lx, Attributes == 0x%lx\n",
    __func__,
    BaseAddress,
    Length,
    Attributes
    ));

  if (!IsValidAttributeUpdate (Length, Attributes)) {
    return EFI_INVALID_PARAMETER;
  }

  return RiscVSetMemoryAttributes (BaseAddress, Length, 0, Attributes);
}

STATIC EFI_MEMORY_ATTRIBUTE_PROTOCOL  mMemoryAttribute = {
  GetMemoryAttributes,
  SetMemoryAttributes,
  ClearMemoryAttributes
};

/**
  Install the EFI memory attribute protocol if paging is enabled. Without
  paging there are no page permissions for the protocol to manage.

  @param  Handle  The handle to install the protocol on.

**/
VOID
InstallMemoryAttributeProtocol (
  IN EFI_HANDLE  Handle
  )
{
  EFI_STATUS  Status;

  if (!RiscVMmuEnabled ()) {
    return;
  }

  Status = gBS->InstallMultipleProtocolInterfaces (
                  &Handle,
                  &gEfiMemoryAttributeProtocolGuid,
                  &mMemoryAttribute,
                  NULL
                  );
  ASSERT_EFI_ERROR (Status);
}
