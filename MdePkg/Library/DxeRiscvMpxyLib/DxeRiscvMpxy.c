/** @file
  This module implements functions used by MPXY clients.

  @par Glossary:
    - MPXY - Message Proxy extension in the RISC-V SBI specification

  Copyright (c) 2026, Qualcomm Technologies, Inc.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/
#include <Base.h>
#include <Uefi.h>

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/BaseRiscVSbiLib.h>
#include <Library/DebugLib.h>
#include <Library/DxeRiscvMpxy.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PcdLib.h>
#include <Library/SafeIntLib.h>
#include <Library/SynchronizationLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>

//
// The SBI MPXY disabled address has all bits set in both XLEN-wide words.
//
#define MPXY_INVALID_SHMEM_ADDR  MAX_UINTN
#define MAX_MPXY_OPEN_CHANNELS   32

typedef struct {
  UINTN    Lo;
  UINTN    Hi;
} MPXY_SHMEM_ADDRESS;

typedef struct {
  VOID                  *TempVirt;
  VOID                  *TempPhys;
  UINTN                 TempPages;
  MPXY_SHMEM_ADDRESS    Previous;
  VOID                  *RegisteredPhys;
  BOOLEAN               Busy;
  BOOLEAN               RestorePending;
} MPXY_SHMEM_CONTEXT;

// A failed restore must still be recovered on the registering hart.
STATIC MPXY_SHMEM_CONTEXT  mMpxyShmem;

//
// Serialize every operation that changes SBI shared memory or the library's
// shared channel state.  SBI registrations are per hart, but the transfer
// buffer and recovery context are shared by this library instance.
//
STATIC SPIN_LOCK  mMpxyLock;

typedef struct {
  BOOLEAN    InUse;
  UINTN      ChannelId;
  VOID       *ShmemVirt;
  VOID       *ShmemPhys;
  UINTN      NrEfiPages;
  UINT32     MsgDataMaxLen;
  UINTN      RefCount;
} MPXY_CHANNEL_CONTEXT;

STATIC MPXY_CHANNEL_CONTEXT  mMpxyChannelCtx[MAX_MPXY_OPEN_CHANNELS];

///
/// Set Virtual Address Map Event
///
STATIC EFI_EVENT  mDxeRiscVMpxyLibVirtualNotifyEvent = NULL;

STATIC BOOLEAN  mMpxyLibraryInitialized = FALSE;

/**
  Constructor for the MPXY library.

  Initialize the inter-hart transaction lock before any public MPXY API can
  access the shared transfer or channel state.

  @retval EFI_SUCCESS  The lock was initialized.
**/
EFI_STATUS
EFIAPI
DxeRiscvMpxyLibConstructor (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  InitializeSpinLock (&mMpxyLock);
  return EFI_SUCCESS;
}

/**
  Acquire the MPXY transaction lock without waiting.

  @retval EFI_SUCCESS    The caller owns the transaction lock.
  @retval EFI_NOT_READY  Another MPXY operation is in progress.
**/
STATIC
EFI_STATUS
SbiMpxyAcquireLock (
  VOID
  )
{
  return AcquireSpinLockOrFail (&mMpxyLock) ? EFI_SUCCESS : EFI_NOT_READY;
}

/**
  Convert the physical channel shared memory address.

  @param[in]    Event   The event that is being processed.
  @param[in]    Context The Event Context.
**/
VOID
EFIAPI
DxeRiscVMpxyLibVirtualNotify (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  UINTN  Index;

  //
  // If there have been no runtime registrations, then just return
  //
  if (mMpxyShmem.TempVirt == NULL) {
    return;
  }

  for (Index = 0; Index < MAX_MPXY_OPEN_CHANNELS; Index++) {
    if (mMpxyChannelCtx[Index].InUse && (mMpxyChannelCtx[Index].ShmemVirt != NULL)) {
      gRT->ConvertPointer (0, (VOID **)&mMpxyChannelCtx[Index].ShmemVirt);
    }
  }

  gRT->ConvertPointer (0, (VOID **)&mMpxyShmem.TempVirt);
}

/**
  Find the channel context structure from a given ChannelID.

  @param[in]    ChannelId   Id of the channel being searched

  @retval On success, pointer to a MPXY channel context, NULL otherwise
**/
STATIC
MPXY_CHANNEL_CONTEXT *
FindChannelContext (
  IN UINTN  ChannelId
  )
{
  UINTN  Index;

  for (Index = 0; Index < MAX_MPXY_OPEN_CHANNELS; Index++) {
    if (mMpxyChannelCtx[Index].InUse && (mMpxyChannelCtx[Index].ChannelId == ChannelId)) {
      return &mMpxyChannelCtx[Index];
    }
  }

  return NULL;
}

/**
   Allocate a free channel context.

   @retval Pointer to free channel context
**/
STATIC
MPXY_CHANNEL_CONTEXT *
AllocChannelContext (
  VOID
  )
{
  UINTN  Index;

  for (Index = 0; Index < MAX_MPXY_OPEN_CHANNELS; Index++) {
    if (!mMpxyChannelCtx[Index].InUse) {
      return &mMpxyChannelCtx[Index];
    }
  }

  return NULL;
}

/**
   Get the size of shared memory for MPXY set with SBI.

   @param[out]    ShmemSize    Size of the shared memory
   @retval EFI_SUCCESS on success
   @retval Error as returned by SBI translated to corresponding EFI error
**/
STATIC
EFI_STATUS
EFIAPI
SbiMpxyGetShmemSize (
  OUT UINT64  *ShmemSize
  )
{
  SBI_RET  Ret;

  if (ShmemSize == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  Ret = SbiCall (
          SBI_EXT_MPXY,
          SBI_EXT_MPXY_GET_SHMEM_SIZE,
          0
          );

  if (Ret.Error == SBI_SUCCESS) {
    *ShmemSize = Ret.Value;
    return EFI_SUCCESS;
  }

  *ShmemSize = 0;
  return TranslateError (Ret.Error);
}

/**
  Set an SBI shared-memory address, preserving both XLEN-wide address words.

  @param[in]  Address   Address to register.
  @param[in]  ShmemVirt Virtual address for the returned previous address.
  @param[out] Previous  Previous address, or NULL when no readback is requested.

  @retval EFI_SUCCESS            The address was registered.
  @retval EFI_INVALID_PARAMETER  Invalid readback buffer or SBI parameters.
  @retval EFI_LOAD_ERROR         SBI rejected the shared-memory address.
  @retval EFI_DEVICE_ERROR       SBI could not set shared memory.
**/
STATIC
EFI_STATUS
SbiMpxySetShmem (
  IN CONST MPXY_SHMEM_ADDRESS  *Address,
  IN VOID                     *ShmemVirt OPTIONAL,
  OUT MPXY_SHMEM_ADDRESS       *Previous OPTIONAL
  )
{
  SBI_RET  Ret;
  UINTN    Flags;
  UINTN    *Readback;

  if ((Address == NULL) || ((Previous != NULL) && (ShmemVirt == NULL))) {
    return EFI_INVALID_PARAMETER;
  }

  Flags = (Previous != NULL) ?
          SBI_EXT_MPXY_SHMEM_FLAG_OVERWRITE_RETURN :
          SBI_EXT_MPXY_SHMEM_FLAG_OVERWRITE;

  Ret = SbiCall (
          SBI_EXT_MPXY,
          SBI_EXT_MPXY_SET_SHMEM,
          3,
          Address->Lo,
          Address->Hi,
          Flags
          );
  if (Ret.Error != SBI_SUCCESS) {
    return TranslateError (Ret.Error);
  }

  if (Previous != NULL) {
    Readback     = ShmemVirt;
    Previous->Lo = Readback[0];
    Previous->Hi = Readback[1];
  }

  return EFI_SUCCESS;
}

/**
  Restore a pending registration on the hart that registered it.

  Keep the saved address and allocation intact if SBI still references them.
  Call only after the active transfer has completed.

  @retval EFI_SUCCESS  No restoration remains pending.
  @return An EFI error translated from the SBI SET_SHMEM result.
**/
STATIC
EFI_STATUS
SbiMpxyRestoreShmem (
  VOID
  )
{
  EFI_STATUS  Status;

  if (!mMpxyShmem.RestorePending) {
    return EFI_SUCCESS;
  }

  Status = SbiMpxySetShmem (&mMpxyShmem.Previous, NULL, NULL);
  if (!EFI_ERROR (Status)) {
    mMpxyShmem.RestorePending = FALSE;
    mMpxyShmem.RegisteredPhys = NULL;
    mMpxyShmem.Previous.Lo    = MPXY_INVALID_SHMEM_ADDR;
    mMpxyShmem.Previous.Hi    = MPXY_INVALID_SHMEM_ADDR;
  }

  return Status;
}

/**
  Begin a serialized shared-memory transaction.

  Recover the previous transaction before replacing the SBI registration.
  Saved addresses are private to this context, not passed through callers.

  @param[in] ShmemPhys  Native physical address of the transfer buffer.
  @param[in] ShmemVirt  Virtual address of the transfer buffer.

  @retval EFI_SUCCESS    The transfer buffer was registered.
  @retval EFI_NOT_READY  A transfer is already active.
  @return An EFI error translated from the SBI SET_SHMEM result.
**/
STATIC
EFI_STATUS
SbiMpxyRegisterShmem (
  IN VOID  *ShmemPhys,
  IN VOID  *ShmemVirt
  )
{
  EFI_STATUS          Status;
  MPXY_SHMEM_ADDRESS  Address;

  if (mMpxyShmem.Busy) {
    return EFI_NOT_READY;
  }

  mMpxyShmem.Busy = TRUE;
  Status          = SbiMpxyRestoreShmem ();
  if (EFI_ERROR (Status)) {
    mMpxyShmem.Busy = FALSE;
    return Status;
  }

  Address.Lo = (UINTN)ShmemPhys;
  Address.Hi = 0;
  Status     = SbiMpxySetShmem (&Address, ShmemVirt, &mMpxyShmem.Previous);
  if (EFI_ERROR (Status)) {
    mMpxyShmem.Busy = FALSE;
    return Status;
  }

  if ((mMpxyShmem.Previous.Lo == Address.Lo) &&
      (mMpxyShmem.Previous.Hi == Address.Hi))
  {
    // Restoring our own buffer would not detach it.
    mMpxyShmem.Previous.Lo = MPXY_INVALID_SHMEM_ADDR;
    mMpxyShmem.Previous.Hi = MPXY_INVALID_SHMEM_ADDR;
  }

  mMpxyShmem.RegisteredPhys = ShmemPhys;
  mMpxyShmem.RestorePending = TRUE;
  return EFI_SUCCESS;
}

/**
  Register the library's temporary buffer for a non-channel transfer.

  @retval EFI_SUCCESS    The temporary buffer was registered.
  @retval EFI_NOT_READY  A transfer is already active.
  @return An EFI error translated from the SBI SET_SHMEM result.
**/
STATIC
EFI_STATUS
SbiMpxyRegisterTempShmem (
  VOID
  )
{
  return SbiMpxyRegisterShmem (mMpxyShmem.TempPhys, mMpxyShmem.TempVirt);
}

/**
  Finish a transfer and retain recovery state if restoration fails.

  @retval EFI_SUCCESS  The previous registration was restored.
  @return An EFI error translated from the SBI SET_SHMEM result.
**/
STATIC
EFI_STATUS
SbiMpxyFinishShmem (
  VOID
  )
{
  EFI_STATUS  Status;

  Status           = SbiMpxyRestoreShmem ();
  mMpxyShmem.Busy = FALSE;
  return Status;
}

/**
   Get list of MPXY channels available in SBI.

   @param[in]  StartIndex    First channel ID to start list from
   @param[out] ChannelList   Array of the MPXY channels IDs returned by SBI
   @param[out] Remaining     Pointer containing the number of channel Ids to be read
   @param[out] Returned      Pointer to the number of channel Ids returned in this call

   @retval EFI_SUCCESS on success
   @retval EFI_NOT_READY if library is not initialised
   @retval EFI error translated from error returned by SBI
**/
STATIC
EFI_STATUS
SbiMpxyGetChannelListLocked (
  IN  UINTN  StartIndex,
  OUT UINTN  *ChannelList,
  OUT UINTN  *Remaining,
  OUT UINTN  *Returned
  )
{
  EFI_STATUS  Status;
  EFI_STATUS  RestoreStatus;
  SBI_RET     Ret;
  UINT32      *Shmem;
  UINTN       Index;

  if ((ChannelList == NULL) || (Remaining == NULL) || (Returned == NULL)) {
    return EFI_INVALID_PARAMETER;
  }

  if (mMpxyShmem.TempVirt == NULL) {
    return EFI_NOT_READY;
  }

  Shmem = mMpxyShmem.TempVirt;

  /* Set the shared memory to memory allocated for non-channel specific reads */
  Status = SbiMpxyRegisterTempShmem ();

  if (EFI_ERROR (Status)) {
    return Status;
  }

  Ret = SbiCall (
          SBI_EXT_MPXY,
          SBI_EXT_MPXY_GET_CHANNEL_IDS,
          1,
          StartIndex
          );

  if (Ret.Error != SBI_SUCCESS) {
    Status = TranslateError (Ret.Error);
    goto RestoreShmem;
  }

  /* Index 0 contains number of channels pending to be read */
  *Remaining = Shmem[0];

  /* Number of channels returned */
  if (Shmem[1] > 0) {
    for (Index = 0; Index < Shmem[1]; Index++) {
      ChannelList[Index] = Shmem[Index + 2];
    }
  }

  *Returned = Shmem[1];

  /* Switch back to old shared memory */
  Status = EFI_SUCCESS;

RestoreShmem:
  RestoreStatus = SbiMpxyFinishShmem ();
  if (EFI_ERROR (RestoreStatus)) {
    return RestoreStatus;
  }

  return Status;
}

EFI_STATUS
EFIAPI
SbiMpxyGetChannelList (
  IN  UINTN  StartIndex,
  OUT UINTN  *ChannelList,
  OUT UINTN  *Remaining,
  OUT UINTN  *Returned
  )
{
  EFI_STATUS  Status;

  Status = SbiMpxyAcquireLock ();
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = SbiMpxyGetChannelListLocked (StartIndex, ChannelList, Remaining, Returned);
  ReleaseSpinLock (&mMpxyLock);
  return Status;
}

/**
   Read MPXY channel attributes from the SBI.

   @param[in]  ChannelId    ID of the channel to read attributes
   @param[in]  BaseAttrId   Base Attribute ID from where to read attributes
   @param[in]  NrAttrs      Number of attributes to read
   @param[out] Attrs        Array of the attributes read

   @retval EFI_SUCCESS on success
   @retval EFI_NOT_READY if MPXY library is not initialized
   @retval EFI error translated from SBI error code
 **/
STATIC
EFI_STATUS
SbiMpxyReadChannelAttrsLocked (
  IN UINTN    ChannelId,
  IN UINT32   BaseAttrId,
  IN UINT32   NrAttrs,
  OUT UINT32  *Attrs
  )
{
  EFI_STATUS  Status;
  EFI_STATUS  RestoreStatus;
  SBI_RET     Ret;

  if ((Attrs == NULL) || (NrAttrs == 0)) {
    return EFI_INVALID_PARAMETER;
  }

  if (mMpxyShmem.TempVirt == NULL) {
    return EFI_NOT_READY;
  }

  /* Set the shared memory to memory allocated for non-channel specific reads */
  Status = SbiMpxyRegisterTempShmem ();

  if (EFI_ERROR (Status)) {
    return Status;
  }

  Ret = SbiCall (
          SBI_EXT_MPXY,
          SBI_EXT_MPXY_READ_ATTRS,
          3,
          ChannelId,
          BaseAttrId, /* Base attribute Id */
          NrAttrs     /* Number of attributes */
          );

  if (Ret.Error != SBI_SUCCESS) {
    Status = TranslateError (Ret.Error);
    goto RestoreShmem;
  }

  CopyMem (
    Attrs,
    mMpxyShmem.TempVirt,
    sizeof (UINT32) * NrAttrs
    );

  Status = EFI_SUCCESS;

RestoreShmem:
  RestoreStatus = SbiMpxyFinishShmem ();
  if (EFI_ERROR (RestoreStatus)) {
    return RestoreStatus;
  }

  return Status;
}

EFI_STATUS
EFIAPI
SbiMpxyReadChannelAttrs (
  IN UINTN    ChannelId,
  IN UINT32   BaseAttrId,
  IN UINT32   NrAttrs,
  OUT UINT32  *Attrs
  )
{
  EFI_STATUS  Status;

  Status = SbiMpxyAcquireLock ();
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = SbiMpxyReadChannelAttrsLocked (ChannelId, BaseAttrId, NrAttrs, Attrs);
  ReleaseSpinLock (&mMpxyLock);
  return Status;
}

/**
   Open an MPXY channel identified by the channel Id.

   @param[in] ChannelId    Id of the channel to be opened

   @retval EFI_SUCCESS On success
   @retval EFI_NOT_READY if library is not initialized
   @retval EFI_INVALID_PARAMETER if Channel information or Channel Is is wrong
   @retval EFI_OUT_OF_RESOURCES if new channel cannot be allocated or allocation
           of the shared memory fails
**/
STATIC
EFI_STATUS
SbiMpxyChannelOpenLocked (
  IN UINTN  ChannelId
  )
{
  MPXY_CHANNEL_CONTEXT  *ChannelCtx;
  UINT32                Attributes[MpxyChanAttrMax]; // space to read id and version
  UINT32                ChanDataLen;
  VOID                  *SbiShmem;
  UINTN                 NrEfiPages;
  EFI_STATUS            Status;

  if (mMpxyShmem.TempVirt == NULL) {
    return EFI_NOT_READY;
  }

  ChannelCtx = FindChannelContext (ChannelId);
  if (ChannelCtx != NULL) {
    ChannelCtx->RefCount++;
    return EFI_SUCCESS;
  }

  Status = SbiMpxyReadChannelAttrsLocked (
             ChannelId,
             0,
             MpxyChanAttrMax,
             &Attributes[0]
             );

  if (EFI_ERROR (Status)) {
    return Status;
  }

  ChanDataLen = Attributes[MpxyChanAttrMsgDataMaxLen];
  if (ChanDataLen == 0) {
    return EFI_INVALID_PARAMETER;
  }

  NrEfiPages = EFI_SIZE_TO_PAGES (ChanDataLen);

  ChannelCtx = AllocChannelContext ();
  if (ChannelCtx == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  SbiShmem = AllocateAlignedRuntimePages (NrEfiPages, EFI_PAGE_SIZE);
  if (SbiShmem == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  ZeroMem (ChannelCtx, sizeof (*ChannelCtx));
  ChannelCtx->InUse         = TRUE;
  ChannelCtx->ChannelId     = ChannelId;
  ChannelCtx->ShmemVirt     = SbiShmem;
  ChannelCtx->ShmemPhys     = SbiShmem;
  ChannelCtx->NrEfiPages    = NrEfiPages;
  ChannelCtx->MsgDataMaxLen = ChanDataLen;
  ChannelCtx->RefCount      = 1;

  return EFI_SUCCESS;
}

EFI_STATUS
EFIAPI
SbiMpxyChannelOpen (
  IN UINTN  ChannelId
  )
{
  EFI_STATUS  Status;

  Status = SbiMpxyAcquireLock ();
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = SbiMpxyChannelOpenLocked (ChannelId);
  ReleaseSpinLock (&mMpxyLock);
  return Status;
}

/**
   Close a given MPXY channel.

   @param[in] ChannelId   Id of the channel to be closed

   @retval EFI_SUCCESS on success
   @retval EFI_NOT_FOUND is context related to ChannelId could not be found
**/
STATIC
EFI_STATUS
SbiMpxyChannelCloseLocked (
  IN UINTN  ChannelId
  )
{
  MPXY_CHANNEL_CONTEXT  *ChannelCtx;
  EFI_STATUS            Status;

  if (mMpxyShmem.Busy) {
    return EFI_NOT_READY;
  }

  ChannelCtx = FindChannelContext (ChannelId);
  if (ChannelCtx == NULL) {
    return EFI_NOT_FOUND;
  }

  if (ChannelCtx->RefCount > 1) {
    ChannelCtx->RefCount--;
    return EFI_SUCCESS;
  }

  if (mMpxyShmem.RegisteredPhys == ChannelCtx->ShmemPhys) {
    Status = SbiMpxyRestoreShmem ();
    if (EFI_ERROR (Status)) {
      return Status;
    }
  }

  if ((ChannelCtx->ShmemVirt != NULL) && (ChannelCtx->NrEfiPages != 0)) {
    FreeAlignedPages (ChannelCtx->ShmemVirt, ChannelCtx->NrEfiPages);
  }

  ZeroMem (ChannelCtx, sizeof (*ChannelCtx));
  return EFI_SUCCESS;
}

EFI_STATUS
EFIAPI
SbiMpxyChannelClose (
  IN UINTN  ChannelId
  )
{
  EFI_STATUS  Status;

  Status = SbiMpxyAcquireLock ();
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = SbiMpxyChannelCloseLocked (ChannelId);
  ReleaseSpinLock (&mMpxyLock);
  return Status;
}

/**
   Send a message over an MPXY channel.

   @param[in] ChannelId     Id of the channel on which message is to be sent
   @param[in] MessageId     Id of the message being sent
   @param[in] Message       Pointer to the buffer containing the message
   @param[in] MessageDataLen Size of the message being sent
   @param[out] Response     Pointer to the buffer on which response will be received
   @param[out] ResponseLen  Size of the response

   @retval EFI_SUCCESS on success
   @retval EFI_NOT_READY if channel context is not found or is invalid
   @retval EFI_INVALID_PARAMETER if length of the message data is more than channel can carry
   @retval EFI error translated from error returned by SBI
**/
STATIC
EFI_STATUS
SbiMpxySendMessageLocked (
  IN UINTN   ChannelId,
  IN UINTN   MessageId,
  IN VOID    *Message,
  IN UINTN   MessageDataLen,
  OUT VOID   *Response,
  OUT UINTN  *ResponseLen
  )
{
  MPXY_CHANNEL_CONTEXT  *ChannelCtx;
  SBI_RET               Ret;
  EFI_STATUS            Status;
  EFI_STATUS            RestoreStatus;
  UINTN                 Virt;

  if (mMpxyShmem.TempVirt == NULL) {
    return EFI_NOT_READY;
  }

  ChannelCtx = FindChannelContext (ChannelId);
  if ((ChannelCtx == NULL) || !ChannelCtx->InUse || (ChannelCtx->ShmemVirt == NULL)) {
    return EFI_NOT_READY;
  }

  if (MessageDataLen > ChannelCtx->MsgDataMaxLen) {
    return EFI_INVALID_PARAMETER;
  }

  Status = SbiMpxyRegisterShmem (
             ChannelCtx->ShmemPhys,
             ChannelCtx->ShmemVirt
             );
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Virt = (UINTN)ChannelCtx->ShmemVirt;

  /* Copy message to Hart's shared memory */
  CopyMem (
    (VOID *)Virt,
    Message,
    MessageDataLen
    );

  Ret = SbiCall (
          SBI_EXT_MPXY,
          SBI_EXT_MPXY_SEND_MSG_WITH_RESP,
          3,
          ChannelId,
          MessageId,
          MessageDataLen
          );

  if ((Ret.Error == SBI_SUCCESS) && (Response != NULL)) {
    /* Copy the response to out buffer */
    CopyMem (
      Response,
      (const VOID *)Virt,
      Ret.Value
      );
    if (ResponseLen != NULL) {
      *ResponseLen = Ret.Value;
    }
  }

  RestoreStatus = SbiMpxyFinishShmem ();

  if (EFI_ERROR (RestoreStatus)) {
    return RestoreStatus;
  }

  return TranslateError (Ret.Error);
}

EFI_STATUS
EFIAPI
SbiMpxySendMessage (
  IN UINTN   ChannelId,
  IN UINTN   MessageId,
  IN VOID    *Message,
  IN UINTN   MessageDataLen,
  OUT VOID   *Response,
  OUT UINTN  *ResponseLen
  )
{
  EFI_STATUS  Status;

  Status = SbiMpxyAcquireLock ();
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = SbiMpxySendMessageLocked (
             ChannelId,
             MessageId,
             Message,
             MessageDataLen,
             Response,
             ResponseLen
             );
  ReleaseSpinLock (&mMpxyLock);
  return Status;
}

/**
  Initialize the MPXY library

  @retval  EFI_SUCCESS            Library is successfully initialized.
  @retval  EFI_ALREADY_STARTED    Library is already initialized.
  @retval  EFI_OUT_OF_RESOURCES   Not enough memory to allocate.
**/
STATIC
RETURN_STATUS
SbiMpxyLibInitLocked (
  VOID
  )
{
  EFI_STATUS  Status;
  UINT64      ShmemSize;

  if (mMpxyLibraryInitialized) {
    return EFI_ALREADY_STARTED;
  }

  Status = SbiProbeExtension (SBI_EXT_MPXY);

  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = SbiMpxyGetShmemSize (&ShmemSize);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  //
  // Allocate memory shared with the SBI implementation for initial MPXY
  // communications until channels are initialized by their respective drivers.
  //
  mMpxyShmem.TempVirt = AllocateAlignedRuntimePages (
                         EFI_SIZE_TO_PAGES (ShmemSize),
                         ShmemSize // Align
                         );

  if (mMpxyShmem.TempVirt == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  mMpxyShmem.Previous.Lo = MPXY_INVALID_SHMEM_ADDR;
  mMpxyShmem.Previous.Hi = MPXY_INVALID_SHMEM_ADDR;
  mMpxyShmem.TempPages   = EFI_SIZE_TO_PAGES (ShmemSize);
  mMpxyShmem.TempPhys    = mMpxyShmem.TempVirt;

  //
  // Register SetVirtualAddressMap () notify function
  //
  Status = gBS->CreateEvent (
                  EVT_SIGNAL_VIRTUAL_ADDRESS_CHANGE,
                  TPL_NOTIFY,
                  DxeRiscVMpxyLibVirtualNotify,
                  NULL,
                  &mDxeRiscVMpxyLibVirtualNotifyEvent
                  );
  if (EFI_ERROR (Status)) {
    FreeAlignedPages (mMpxyShmem.TempVirt, mMpxyShmem.TempPages);
    mMpxyShmem.TempVirt  = NULL;
    mMpxyShmem.TempPhys  = NULL;
    mMpxyShmem.TempPages = 0;
    return Status;
  }

  mMpxyLibraryInitialized = TRUE;

  return Status;
}

RETURN_STATUS
EFIAPI
SbiMpxyLibInit (
  VOID
  )
{
  RETURN_STATUS  Status;

  Status = SbiMpxyAcquireLock ();
  if (RETURN_ERROR (Status)) {
    return Status;
  }

  Status = SbiMpxyLibInitLocked ();
  ReleaseSpinLock (&mMpxyLock);
  return Status;
}

/**
  Deinitialize the MPXY library before ExitBootServices().

  A pending restore must succeed on the registering hart before the temporary
  buffer or event can be released.

  @retval EFI_SUCCESS            Resources were released, or already absent.
  @retval EFI_NOT_READY          A shared-memory transfer is active.
  @retval EFI_ACCESS_DENIED      Open channel contexts still need the library.
  @retval EFI_INVALID_PARAMETER  SBI parameters or the event handle are invalid.
  @retval EFI_LOAD_ERROR         SBI rejected the previous shared-memory address.
  @retval EFI_DEVICE_ERROR       SBI restoration failed; resources are retained.
  @return Any other EFI error translated from the SBI SET_SHMEM result.
**/
STATIC
RETURN_STATUS
SbiMpxyLibDeinitLocked (
  VOID
  )
{
  EFI_STATUS  Status;
  UINTN       Index;

  if (mMpxyShmem.Busy) {
    return EFI_NOT_READY;
  }

  for (Index = 0; Index < MAX_MPXY_OPEN_CHANNELS; Index++) {
    if (mMpxyChannelCtx[Index].InUse) {
      return EFI_ACCESS_DENIED;
    }
  }

  Status = SbiMpxyRestoreShmem ();
  if (EFI_ERROR (Status)) {
    return Status;
  }

  if (mDxeRiscVMpxyLibVirtualNotifyEvent != NULL) {
    Status = gBS->CloseEvent (mDxeRiscVMpxyLibVirtualNotifyEvent);
    if (EFI_ERROR (Status)) {
      return Status;
    }

    mDxeRiscVMpxyLibVirtualNotifyEvent = NULL;
  }

  if ((mMpxyShmem.TempVirt != NULL) && (mMpxyShmem.TempPages != 0)) {
    FreeAlignedPages (mMpxyShmem.TempVirt, mMpxyShmem.TempPages);
  }

  ZeroMem (&mMpxyShmem, sizeof (mMpxyShmem));
  mMpxyLibraryInitialized = FALSE;
  return EFI_SUCCESS;
}

RETURN_STATUS
EFIAPI
SbiMpxyLibDeinit (
  VOID
  )
{
  RETURN_STATUS  Status;

  Status = SbiMpxyAcquireLock ();
  if (RETURN_ERROR (Status)) {
    return Status;
  }

  Status = SbiMpxyLibDeinitLocked ();
  ReleaseSpinLock (&mMpxyLock);
  return Status;
}
