/** @file
  Minimal SBI MPXY transport for a single-hart Standalone MM domain.

  The MM core allocates and retains its own shared page. OpenSBI saves that
  page as part of the domain context, independently of DXE's runtime channels.

  Copyright (c) 2026, American Megatrends International LLC.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Library/BaseMemoryLib.h>
#include <Library/BaseRiscVSbiLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/MmRiscvMpxyLib.h>
#include <IndustryStandard/RiscVRpmiMm.h>

STATIC VOID   *mMmShmem;
STATIC UINTN  mMmShmemSize;

EFI_STATUS
EFIAPI
MmMpxyInitialize (
  VOID
  )
{
  SBI_RET     Ret;
  EFI_STATUS  Status;
  VOID        *Shmem;
  UINTN       Pages;

  if (mMmShmem != NULL) {
    return EFI_SUCCESS;
  }

  Status = SbiProbeExtension (SBI_EXT_MPXY);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Ret = SbiCall (SBI_EXT_MPXY, SBI_EXT_MPXY_GET_SHMEM_SIZE, 0);
  if (Ret.Error != SBI_SUCCESS) {
    return TranslateError (Ret.Error);
  }

  if ((Ret.Value < EFI_PAGE_SIZE) ||
      (Ret.Value > MAX_UINTN - EFI_PAGE_MASK) ||
      ((Ret.Value & (Ret.Value - 1)) != 0))
  {
    return EFI_BAD_BUFFER_SIZE;
  }

  Pages = EFI_SIZE_TO_PAGES (Ret.Value);
  Shmem = AllocateAlignedPages (Pages, Ret.Value);
  if (Shmem == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  Ret = SbiCall (
          SBI_EXT_MPXY,
          SBI_EXT_MPXY_SET_SHMEM,
          3,
          (UINTN)Shmem,
          (UINTN)0,
          SBI_EXT_MPXY_SHMEM_FLAG_OVERWRITE
          );
  if (Ret.Error != SBI_SUCCESS) {
    FreeAlignedPages (Shmem, Pages);
    return TranslateError (Ret.Error);
  }

  mMmShmem     = Shmem;
  mMmShmemSize = EFI_PAGES_TO_SIZE (Pages);
  return EFI_SUCCESS;
}

EFI_STATUS
EFIAPI
MmMpxyCheckRpmiChannel (
  IN UINTN   ChannelId,
  IN UINT32  ServiceGroupId
  )
{
  SBI_RET  Ret;
  UINT32   *Attributes;

  if (mMmShmem == NULL) {
    return EFI_NOT_READY;
  }

  Ret = SbiCall (SBI_EXT_MPXY, SBI_EXT_MPXY_READ_ATTRS, 3, ChannelId, (UINTN)0, (UINTN)3);
  if (Ret.Error != SBI_SUCCESS) {
    return TranslateError (Ret.Error);
  }

  Attributes = mMmShmem;
  if ((Attributes[0] != RPMI_MPXY_PROTOCOL_ID) ||
      (RPMI_VERSION_MAJOR (Attributes[1]) != 1) ||
      (Attributes[2] < sizeof (RPMI_MM_REQFWD_RETRIEVE_RESPONSE)) ||
      (Attributes[2] > mMmShmemSize))
  {
    return EFI_UNSUPPORTED;
  }

  Ret = SbiCall (
          SBI_EXT_MPXY,
          SBI_EXT_MPXY_READ_ATTRS,
          3,
          ChannelId,
          (UINTN)RPMI_SERVICE_GROUP_ATTRIBUTE,
          (UINTN)2
          );
  if (Ret.Error != SBI_SUCCESS) {
    return TranslateError (Ret.Error);
  }

  if ((Attributes[0] != ServiceGroupId) || (RPMI_VERSION_MAJOR (Attributes[1]) != 1)) {
    return EFI_UNSUPPORTED;
  }

  return EFI_SUCCESS;
}

EFI_STATUS
EFIAPI
MmMpxySendMessage (
  IN UINTN       ChannelId,
  IN UINTN       MessageId,
  IN CONST VOID  *Message OPTIONAL,
  IN UINTN       MessageSize,
  OUT VOID       *Response,
  IN OUT UINTN   *ResponseSize
  )
{
  SBI_RET  Ret;
  UINTN    Capacity;

  if ((Response == NULL) || (ResponseSize == NULL) ||
      ((MessageSize != 0) && (Message == NULL)))
  {
    return EFI_INVALID_PARAMETER;
  }

  Capacity      = *ResponseSize;
  *ResponseSize = 0;
  if (mMmShmem == NULL) {
    return EFI_NOT_READY;
  }

  if (MessageSize > mMmShmemSize) {
    return EFI_BAD_BUFFER_SIZE;
  }

  if (MessageSize != 0) {
    CopyMem (mMmShmem, Message, MessageSize);
  }

  Ret = SbiCall (
          SBI_EXT_MPXY,
          SBI_EXT_MPXY_SEND_MSG_WITH_RESP,
          3,
          ChannelId,
          MessageId,
          MessageSize
          );
  if (Ret.Error != SBI_SUCCESS) {
    return TranslateError (Ret.Error);
  }

  if ((Ret.Value > Capacity) || (Ret.Value > mMmShmemSize)) {
    return EFI_BAD_BUFFER_SIZE;
  }

  *ResponseSize = Ret.Value;
  CopyMem (Response, mMmShmem, Ret.Value);
  return EFI_SUCCESS;
}
