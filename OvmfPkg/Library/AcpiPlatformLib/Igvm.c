/** @file
  OVMF ACPI IGVM support

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <IndustryStandard/IgvmData.h>
#include <Library/AcpiPlatformLib.h>
#include <Library/BaseLib.h>
#include <Library/DebugLib.h>
#include <Library/HobLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Protocol/AcpiTable.h>

UINT32
EFIAPI
IgvmGetAcpiPolicy (
  VOID
  )
{
  EFI_HOB_GUID_TYPE  *Hob;
  EFI_IGVM_DATA_HOB  *IgvmData;
  UINT32             Policy;

  for (Hob = GetFirstGuidHob (&gEfiIgvmDataHobGuid);
       Hob != NULL;
       Hob = GetNextGuidHob (&gEfiIgvmDataHobGuid, GET_NEXT_HOB (Hob)))
  {
    IgvmData = (EFI_IGVM_DATA_HOB *)(Hob + 1);
    if ((IgvmData->DataType == EFI_IGVM_DATA_TYPE_ACPI_POLICY) &&
        (IgvmData->Length == sizeof (UINT32)))
    {
      Policy = ReadUnaligned32 ((UINT32 *)(UINTN)IgvmData->Address);
      DEBUG ((DEBUG_INFO, "%a: igvm acpi policy found: %u\n", __func__, Policy));
      return Policy;
    }
  }

  return EFI_IGVM_ACPI_POLICY_NONE;
}

EFI_STATUS
EFIAPI
InstallIgvmTables (
  IN   EFI_ACPI_TABLE_PROTOCOL  *AcpiProtocol
  )
{
  EFI_STATUS         Status;
  EFI_HOB_GUID_TYPE  *Hob;
  EFI_IGVM_DATA_HOB  *IgvmData;
  UINTN              TableKey;
  EFI_HANDLE         AcpiHandle;

  for (Hob = GetFirstGuidHob (&gEfiIgvmDataHobGuid);
       Hob != NULL;
       Hob = GetNextGuidHob (&gEfiIgvmDataHobGuid, GET_NEXT_HOB (Hob)))
  {
    IgvmData = (EFI_IGVM_DATA_HOB *)(Hob + 1);
    if (IgvmData->DataType == EFI_IGVM_DATA_TYPE_ACPI_TABLE) {
      Status = AcpiProtocol->InstallAcpiTable (
                               AcpiProtocol,
                               (VOID *)(UINTN)IgvmData->Address,
                               IgvmData->Length,
                               &TableKey
                               );
      if (EFI_ERROR (Status)) {
        ASSERT_EFI_ERROR (Status);
        return Status;
      }
    }
  }

  AcpiHandle = NULL;
  Status     = gBS->InstallProtocolInterface (
                      &AcpiHandle,
                      &gQemuAcpiTableNotifyProtocolGuid,
                      EFI_NATIVE_INTERFACE,
                      NULL
                      );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  return EFI_SUCCESS;
}
