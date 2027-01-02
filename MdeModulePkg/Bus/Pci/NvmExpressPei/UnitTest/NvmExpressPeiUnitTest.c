/** @file
  Host-based unit tests for NvmExpressPei buffer alignment handling.

  Exercises NVMe PRP1 DWORD alignment enforcement in NvmePassThruExecute() and
  aligned/unaligned reads through EFI_PEI_RECOVERY_BLOCK_IO_PPI and
  EFI_PEI_RECOVERY_BLOCK_IO2_PPI against an in-memory mock NVMe controller.

  Copyright (c) 2026, ShadowMov. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <PiPei.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UnitTestLib.h>

#include "../NvmExpressPei.h"

#define UNIT_TEST_APP_NAME     "NvmExpressPeiUnitTest"
#define UNIT_TEST_APP_VERSION  "1.0"

#define MOCK_NAMESPACE_ID    1
#define MOCK_LAST_BLOCK      32767
#define MOCK_CANARY_BYTE     0x5AU
#define MOCK_DATA_PAGES      8
#define NVME_SC_INV_PRP_OFF  0x13U
#define NVME_SC_DATA_XFER    0x04U

STATIC PEI_NVME_CONTROLLER_PRIVATE_DATA  mPrivate;
STATIC PEI_NVME_NAMESPACE_INFO           mNamespace;
STATIC NVME_ADMIN_CONTROLLER_DATA        mControllerData;
STATIC VOID                              *mDmaPool;
STATIC VOID                              *mTestBufferPages;

STATIC UINTN    mSubmissionCount;
STATIC UINTN    mInvalidPrpCount;
STATIC UINTN    mFailRemaining;
STATIC UINT64   mFirstPrp1;
STATIC UINT64   mFirstPrp2;
STATIC UINT32   mFirstTransferBlocks;
STATIC UINT32   mLastTransferBlocks;
STATIC BOOLEAN  mMockIoMmuEnabled;
STATIC UINTN    mMockIoMmuMapOffset;
STATIC UINTN    mMockIoMmuMapCount;
STATIC UINTN    mMockIoMmuUnmapCount;
STATIC UINT8    mMockIoMmuMappingToken;

/**
  Compute a deterministic test byte for a given block LBA and byte offset.

  @param[in]  Lba         Logical block address.
  @param[in]  ByteOffset  Byte offset within the logical block.

  @return Expected byte value.
**/
STATIC
UINT8
ExpectedSectorByte (
  IN UINT64  Lba,
  IN UINTN   ByteOffset
  )
{
  return (UINT8)((Lba + ByteOffset) ^ ((ByteOffset >> 8) * 13U) ^ 0xA5U);
}

/**
  Mock IOMMU SetAttribute service.

  @param[in]  This         The PPI instance pointer.
  @param[in]  Mapping      The mapping token from Map().
  @param[in]  IoMmuAccess  The requested access attributes.

  @retval EFI_SUCCESS  Always succeeds.
**/
STATIC
EFI_STATUS
EFIAPI
MockIoMmuSetAttribute (
  IN EDKII_IOMMU_PPI  *This,
  IN VOID             *Mapping,
  IN UINT64           IoMmuAccess
  )
{
  return EFI_SUCCESS;
}

/**
  Mock IOMMU Map service.

  @param[in]     This           The PPI instance pointer.
  @param[in]     Operation      DMA operation type.
  @param[in]     HostAddress    Host buffer address.
  @param[in,out] NumberOfBytes  Number of bytes to map.
  @param[out]    DeviceAddress  Mapped device address.
  @param[out]    Mapping        Mapping token.

  @retval EFI_SUCCESS  Always succeeds.
**/
STATIC
EFI_STATUS
EFIAPI
MockIoMmuMap (
  IN     EDKII_IOMMU_PPI        *This,
  IN     EDKII_IOMMU_OPERATION  Operation,
  IN     VOID                   *HostAddress,
  IN OUT UINTN                  *NumberOfBytes,
  OUT    EFI_PHYSICAL_ADDRESS   *DeviceAddress,
  OUT    VOID                   **Mapping
  )
{
  mMockIoMmuMapCount++;
  *DeviceAddress = (EFI_PHYSICAL_ADDRESS)((UINTN)HostAddress + mMockIoMmuMapOffset);
  *Mapping       = &mMockIoMmuMappingToken;
  return EFI_SUCCESS;
}

/**
  Mock IOMMU Unmap service.

  @param[in]  This     The PPI instance pointer.
  @param[in]  Mapping  The mapping token from Map().

  @retval EFI_SUCCESS  Always succeeds.
**/
STATIC
EFI_STATUS
EFIAPI
MockIoMmuUnmap (
  IN EDKII_IOMMU_PPI  *This,
  IN VOID             *Mapping
  )
{
  mMockIoMmuUnmapCount++;
  return EFI_SUCCESS;
}

STATIC EDKII_IOMMU_PPI  mMockIoMmuPpi = {
  EDKII_IOMMU_PPI_REVISION,
  MockIoMmuSetAttribute,
  MockIoMmuMap,
  MockIoMmuUnmap,
  NULL,
  NULL
};

/**
  Mock PeiServicesLocatePpi for DmaMem.c.

  @param[in]      Guid           PPI GUID to locate.
  @param[in]      Instance       PPI instance index.
  @param[in,out]  PpiDescriptor  Optional PPI descriptor output.
  @param[in,out]  Ppi            Located PPI pointer.

  @retval EFI_SUCCESS    Mock IOMMU PPI returned when enabled.
  @retval EFI_NOT_FOUND  No IOMMU PPI installed.
**/
EFI_STATUS
EFIAPI
PeiServicesLocatePpi (
  IN CONST EFI_GUID              *Guid,
  IN UINTN                       Instance,
  IN OUT EFI_PEI_PPI_DESCRIPTOR  **PpiDescriptor  OPTIONAL,
  IN OUT VOID                    **Ppi
  )
{
  if (mMockIoMmuEnabled && CompareGuid (Guid, &gEdkiiIoMmuPpiGuid)) {
    *Ppi = &mMockIoMmuPpi;
    return EFI_SUCCESS;
  }

  return EFI_NOT_FOUND;
}

/**
  Mock PeiServicesAllocatePages for DmaMem.c.

  @param[in]   MemoryType  Requested memory type.
  @param[in]   Pages       Number of 4 KiB pages.
  @param[out]  Memory      Allocated physical address.

  @retval EFI_SUCCESS           Pages allocated.
  @retval EFI_OUT_OF_RESOURCES  Allocation failed.
**/
EFI_STATUS
EFIAPI
PeiServicesAllocatePages (
  IN  EFI_MEMORY_TYPE       MemoryType,
  IN  UINTN                 Pages,
  OUT EFI_PHYSICAL_ADDRESS  *Memory
  )
{
  VOID  *Buffer;

  Buffer = AllocatePages (Pages);
  if (Buffer == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  *Memory = (EFI_PHYSICAL_ADDRESS)(UINTN)Buffer;
  return EFI_SUCCESS;
}

/**
  Mock NvmeControllerInit for timeout recovery path.

  @param[in]  Private  Controller private data.

  @retval EFI_SUCCESS  Always succeeds.
**/
EFI_STATUS
NvmeControllerInit (
  IN PEI_NVME_CONTROLLER_PRIVATE_DATA  *Private
  )
{
  return EFI_SUCCESS;
}

/**
  Get the page offset for specific NVMe base memory regions.

  @param[in]  BaseMemIndex  Base memory region index.

  @return Page offset from Private->Buffer.
**/
UINT32
NvmeBaseMemPageOffset (
  IN UINTN  BaseMemIndex
  )
{
  UINT32  Pages;
  UINTN   Index;
  UINT32  PageSizeList[5];

  PageSizeList[0] = 1;
  PageSizeList[1] = 1;
  PageSizeList[2] = 1;
  PageSizeList[3] = 1;
  PageSizeList[4] = NVME_PRP_SIZE;

  Pages = 0;
  for (Index = 0; Index < BaseMemIndex; Index++) {
    Pages += PageSizeList[Index];
  }

  return Pages;
}

/**
  Fill simulated sector data into memory described by NVMe PRP1/PRP2.

  @param[in]  Prp1        First PRP entry address.
  @param[in]  Prp2        Second PRP entry (page address or PRP list pointer).
  @param[in]  StartLba    Starting logical block address.
  @param[in]  BlockSize   Logical block size in bytes.
  @param[in]  TotalBytes  Total transfer size in bytes.

  @retval EFI_SUCCESS            Data transferred successfully.
  @retval EFI_INVALID_PARAMETER  PRP2 or PRP list entry was not page-aligned.
**/
STATIC
EFI_STATUS
MockWritePrpData (
  IN UINT64  Prp1,
  IN UINT64  Prp2,
  IN UINT64  StartLba,
  IN UINT32  BlockSize,
  IN UINTN   TotalBytes
  )
{
  UINTN   Written;
  UINTN   OffsetInPage;
  UINTN   Chunk;
  UINT8   *Dest;
  UINT64  *PrpList;
  UINTN   PrpEntryCount;
  UINTN   EntryIndex;
  UINTN   Index;
  UINT64  PageAddr;

  Written      = 0;
  OffsetInPage = (UINTN)(Prp1 & (EFI_PAGE_SIZE - 1));
  Chunk        = MIN (TotalBytes, EFI_PAGE_SIZE - OffsetInPage);
  Dest         = (UINT8 *)(UINTN)Prp1;

  for (Index = 0; Index < Chunk; Index++) {
    Dest[Index] = ExpectedSectorByte (
                    StartLba + ((Written + Index) / BlockSize),
                    (Written + Index) % BlockSize
                    );
  }

  Written += Chunk;
  if (Written >= TotalBytes) {
    return EFI_SUCCESS;
  }

  if ((Prp2 == 0) || ((Prp2 & (EFI_PAGE_SIZE - 1)) != 0)) {
    return EFI_INVALID_PARAMETER;
  }

  if ((TotalBytes - Written) <= EFI_PAGE_SIZE) {
    Chunk = TotalBytes - Written;
    Dest  = (UINT8 *)(UINTN)Prp2;
    for (Index = 0; Index < Chunk; Index++) {
      Dest[Index] = ExpectedSectorByte (
                      StartLba + ((Written + Index) / BlockSize),
                      (Written + Index) % BlockSize
                      );
    }

    return EFI_SUCCESS;
  }

  PrpList       = (UINT64 *)(UINTN)Prp2;
  PrpEntryCount = EFI_PAGE_SIZE / sizeof (UINT64);
  EntryIndex    = 0;

  while (Written < TotalBytes) {
    if ((EntryIndex == (PrpEntryCount - 1)) && ((TotalBytes - Written) > EFI_PAGE_SIZE)) {
      PageAddr = PrpList[EntryIndex];
      if ((PageAddr == 0) || ((PageAddr & (EFI_PAGE_SIZE - 1)) != 0)) {
        return EFI_INVALID_PARAMETER;
      }

      PrpList    = (UINT64 *)(UINTN)PageAddr;
      EntryIndex = 0;
      continue;
    }

    PageAddr = PrpList[EntryIndex];
    if ((PageAddr == 0) || ((PageAddr & (EFI_PAGE_SIZE - 1)) != 0)) {
      return EFI_INVALID_PARAMETER;
    }

    Chunk = MIN (TotalBytes - Written, (UINTN)EFI_PAGE_SIZE);
    Dest  = (UINT8 *)(UINTN)PageAddr;
    for (Index = 0; Index < Chunk; Index++) {
      Dest[Index] = ExpectedSectorByte (
                      StartLba + ((Written + Index) / BlockSize),
                      (Written + Index) % BlockSize
                      );
    }

    Written += Chunk;
    EntryIndex++;
  }

  return EFI_SUCCESS;
}

/**
  Mock MMIO write handler simulating NVMe submission/completion queue doorbells.

  @param[in,out]  MmioAddr   Target MMIO register offset.
  @param[in]      MemBuffer  Data written to the register.
  @param[in]      Size       Write width in bytes.

  @retval EFI_SUCCESS  Always succeeds.
**/
EFI_STATUS
NvmeMmioWrite (
  IN OUT UINTN  MmioAddr,
  IN     VOID   *MemBuffer,
  IN     UINTN  Size
  )
{
  UINT8       QueueId;
  UINTN       SqIndex;
  NVME_SQ     *Sq;
  NVME_CQ     *Cq;
  UINT32      BlockCount;
  UINT64      Lba;
  UINT32      BlockSize;
  EFI_STATUS  Status;

  QueueId = NVME_IO_QUEUE;
  if (MmioAddr == NVME_CQHDBL_OFFSET (QueueId, 0)) {
    return EFI_SUCCESS;
  }

  ASSERT (MmioAddr == NVME_SQTDBL_OFFSET (QueueId, 0));

  SqIndex = (mPrivate.SqTdbl[QueueId].Sqt + NVME_CSQ_SIZE) % (NVME_CSQ_SIZE + 1);
  Sq      = &mPrivate.SqBuffer[QueueId][SqIndex];
  Cq      = &mPrivate.CqBuffer[QueueId][mPrivate.CqHdbl[QueueId].Cqh];

  BlockCount = (Sq->Payload.Raw.Cdw12 & 0xFFFFU) + 1U;
  Lba        = ((UINT64)Sq->Payload.Raw.Cdw11 << 32) | Sq->Payload.Raw.Cdw10;
  BlockSize  = mNamespace.Media.BlockSize;

  if (mSubmissionCount == 0) {
    mFirstPrp1           = Sq->Prp[0];
    mFirstPrp2           = Sq->Prp[1];
    mFirstTransferBlocks = BlockCount;
  }

  mSubmissionCount++;
  mLastTransferBlocks = BlockCount;

  ZeroMem (Cq, sizeof (NVME_CQ));
  Cq->Cid = Sq->Cid;
  Cq->Sct = 0;

  if ((Sq->Prp[0] & (sizeof (UINT32) - 1)) != 0) {
    Cq->Sc = NVME_SC_INV_PRP_OFF;
    mInvalidPrpCount++;
  } else if (mFailRemaining > 0) {
    mFailRemaining--;
    Cq->Sc = NVME_SC_DATA_XFER;
  } else {
    Status = MockWritePrpData (
               Sq->Prp[0],
               Sq->Prp[1],
               Lba,
               BlockSize,
               (UINTN)BlockCount * BlockSize
               );
    Cq->Sc = EFI_ERROR (Status) ? NVME_SC_INV_PRP_OFF : 0;
  }

  Cq->Pt = mPrivate.Pt[QueueId] ^ 1;
  return EFI_SUCCESS;
}

/**
  Reset mock controller state and namespace configuration before a test.

  @param[in]  BlockSize  Logical block size in bytes.
  @param[in]  Mdts       Controller MDTS value (0 means unlimited).
**/
STATIC
VOID
ResetMockController (
  IN UINT32  BlockSize,
  IN UINT8   Mdts
  )
{
  ZeroMem (&mPrivate, sizeof (mPrivate));
  ZeroMem (&mNamespace, sizeof (mNamespace));
  ZeroMem (&mControllerData, sizeof (mControllerData));
  ZeroMem (mDmaPool, NVME_MEM_MAX_PAGES * EFI_PAGE_SIZE);

  mSubmissionCount     = 0;
  mInvalidPrpCount     = 0;
  mFailRemaining       = 0;
  mFirstPrp1           = 0;
  mFirstPrp2           = 0;
  mFirstTransferBlocks = 0;
  mLastTransferBlocks  = 0;
  mMockIoMmuEnabled    = FALSE;
  mMockIoMmuMapOffset  = 0;
  mMockIoMmuMapCount   = 0;
  mMockIoMmuUnmapCount = 0;

  mControllerData.Nn   = 1;
  mControllerData.Mdts = Mdts;

  mPrivate.Signature               = NVME_PEI_CONTROLLER_PRIVATE_DATA_SIGNATURE;
  mPrivate.Buffer                  = mDmaPool;
  mPrivate.SqBuffer[NVME_IO_QUEUE] = (NVME_SQ *)((UINT8 *)mDmaPool + (2 * EFI_PAGE_SIZE));
  mPrivate.CqBuffer[NVME_IO_QUEUE] = (NVME_CQ *)((UINT8 *)mDmaPool + (3 * EFI_PAGE_SIZE));
  mPrivate.ControllerData          = &mControllerData;
  mPrivate.ActiveNamespaceNum      = 1;
  mPrivate.NamespaceInfo           = &mNamespace;
  mPrivate.PassThruMode.Attributes = EFI_NVM_EXPRESS_PASS_THRU_ATTRIBUTES_PHYSICAL |
                                     EFI_NVM_EXPRESS_PASS_THRU_ATTRIBUTES_LOGICAL |
                                     EFI_NVM_EXPRESS_PASS_THRU_ATTRIBUTES_CMD_SET_NVM;
  mPrivate.PassThruMode.IoAlign     = sizeof (UINTN);
  mPrivate.PassThruMode.NvmeVersion = EDKII_PEI_NVM_EXPRESS_PASS_THRU_PPI_REVISION;
  mPrivate.NvmePassThruPpi.Mode     = &mPrivate.PassThruMode;
  mPrivate.NvmePassThruPpi.PassThru = NvmePassThru;
  mPrivate.BlkIoPpi.ReadBlocks      = NvmeBlockIoPeimReadBlocks;
  mPrivate.BlkIo2Ppi.ReadBlocks     = NvmeBlockIoPeimReadBlocks2;

  mNamespace.NamespaceId     = MOCK_NAMESPACE_ID;
  mNamespace.Media.BlockSize = BlockSize;
  mNamespace.Media.LastBlock = MOCK_LAST_BLOCK;
  mNamespace.Controller      = &mPrivate;
}

/**
  Verify that a read populated the target range accurately without corrupting
  neighboring guard bytes.

  @param[in]  Base           Base of the scratch buffer.
  @param[in]  TotalCapacity  Total size of the scratch buffer in bytes.
  @param[in]  Offset         Byte offset where read data begins.
  @param[in]  Length         Number of bytes read.
  @param[in]  StartLba       Starting LBA of the read.
  @param[in]  BlockSize      Logical block size in bytes.

  @retval TRUE   Data and guard bytes match expectations.
  @retval FALSE  Data or guard byte mismatch detected.
**/
STATIC
BOOLEAN
VerifyReadBufferAndCanaries (
  IN CONST UINT8  *Base,
  IN UINTN        TotalCapacity,
  IN UINTN        Offset,
  IN UINTN        Length,
  IN UINT64       StartLba,
  IN UINT32       BlockSize
  )
{
  UINTN  Index;
  UINT8  Expected;

  for (Index = 0; Index < Offset; Index++) {
    if (Base[Index] != MOCK_CANARY_BYTE) {
      return FALSE;
    }
  }

  for (Index = 0; Index < Length; Index++) {
    Expected = ExpectedSectorByte (
                 StartLba + (Index / BlockSize),
                 Index % BlockSize
                 );
    if (Base[Offset + Index] != Expected) {
      return FALSE;
    }
  }

  for (Index = Offset + Length; Index < TotalCapacity; Index++) {
    if (Base[Index] != MOCK_CANARY_BYTE) {
      return FALSE;
    }
  }

  return TRUE;
}

/**
  Verify that NvmePassThru rejects non-DWORD-aligned buffers without ringing
  the controller doorbell when no IOMMU is present.

  @param[in]  Context  Unit test context.

  @retval UNIT_TEST_PASSED  The test passed.
**/
STATIC
UNIT_TEST_STATUS
EFIAPI
TestPassThruRejectsUnalignedPrp1WithoutIoMmu (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS                                Status;
  EFI_NVM_EXPRESS_PASS_THRU_COMMAND_PACKET  Packet;
  EFI_NVM_EXPRESS_COMMAND                   Command;
  EFI_NVM_EXPRESS_COMPLETION                Completion;
  UINT8                                     *Base;
  UINTN                                     Offset;

  Base = (UINT8 *)mTestBufferPages;

  for (Offset = 1; Offset <= 3; Offset++) {
    ResetMockController (512, 0);
    ZeroMem (&Packet, sizeof (Packet));
    ZeroMem (&Command, sizeof (Command));
    ZeroMem (&Completion, sizeof (Completion));

    Command.Cdw0.Opcode   = NVME_IO_READ_OPC;
    Command.Nsid          = MOCK_NAMESPACE_ID;
    Command.Cdw10         = 10;
    Command.Cdw12         = 0;
    Command.Flags         = CDW10_VALID | CDW12_VALID;
    Packet.NvmeCmd        = &Command;
    Packet.NvmeCompletion = &Completion;
    Packet.TransferBuffer = Base + Offset;
    Packet.TransferLength = 512;
    Packet.CommandTimeout = NVME_GENERIC_TIMEOUT;
    Packet.QueueType      = NVME_IO_QUEUE;

    Status = NvmePassThru (&mPrivate.NvmePassThruPpi, MOCK_NAMESPACE_ID, &Packet);
    UT_ASSERT_STATUS_EQUAL (Status, EFI_INVALID_PARAMETER);
    UT_ASSERT_EQUAL (mSubmissionCount, 0U);
    UT_ASSERT_EQUAL (mInvalidPrpCount, 0U);
  }

  return UNIT_TEST_PASSED;
}

/**
  Verify that NvmePassThru accepts DWORD-aligned buffers without IOMMU.

  @param[in]  Context  Unit test context.

  @retval UNIT_TEST_PASSED  The test passed.
**/
STATIC
UNIT_TEST_STATUS
EFIAPI
TestPassThruAcceptsDwordAlignedPrp1 (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS                                Status;
  EFI_NVM_EXPRESS_PASS_THRU_COMMAND_PACKET  Packet;
  EFI_NVM_EXPRESS_COMMAND                   Command;
  EFI_NVM_EXPRESS_COMPLETION                Completion;
  UINT8                                     *Base;
  UINTN                                     Offsets[3];
  UINTN                                     Index;

  Offsets[0] = 0;
  Offsets[1] = 4;
  Offsets[2] = 8;
  Base       = (UINT8 *)mTestBufferPages;

  for (Index = 0; Index < ARRAY_SIZE (Offsets); Index++) {
    ResetMockController (512, 0);
    SetMem (Base, MOCK_DATA_PAGES * EFI_PAGE_SIZE, MOCK_CANARY_BYTE);
    ZeroMem (&Packet, sizeof (Packet));
    ZeroMem (&Command, sizeof (Command));
    ZeroMem (&Completion, sizeof (Completion));

    Command.Cdw0.Opcode   = NVME_IO_READ_OPC;
    Command.Nsid          = MOCK_NAMESPACE_ID;
    Command.Cdw10         = 20;
    Command.Cdw12         = 0;
    Command.Flags         = CDW10_VALID | CDW12_VALID;
    Packet.NvmeCmd        = &Command;
    Packet.NvmeCompletion = &Completion;
    Packet.TransferBuffer = Base + Offsets[Index];
    Packet.TransferLength = 512;
    Packet.CommandTimeout = NVME_GENERIC_TIMEOUT;
    Packet.QueueType      = NVME_IO_QUEUE;

    Status = NvmePassThru (&mPrivate.NvmePassThruPpi, MOCK_NAMESPACE_ID, &Packet);
    UT_ASSERT_NOT_EFI_ERROR (Status);
    UT_ASSERT_EQUAL (mSubmissionCount, 1U);
    UT_ASSERT_EQUAL (mInvalidPrpCount, 0U);
    UT_ASSERT_EQUAL (mFirstPrp1, (UINT64)(UINTN)(Base + Offsets[Index]));
    UT_ASSERT_TRUE (
      VerifyReadBufferAndCanaries (
        Base,
        MOCK_DATA_PAGES * EFI_PAGE_SIZE,
        Offsets[Index],
        512,
        20,
        512
        )
      );
  }

  return UNIT_TEST_PASSED;
}

/**
  Verify that NvmePassThru rejects a non-DWORD-aligned IOMMU device address
  and unmaps the DMA mapping before returning.

  @param[in]  Context  Unit test context.

  @retval UNIT_TEST_PASSED  The test passed.
**/
STATIC
UNIT_TEST_STATUS
EFIAPI
TestPassThruRejectsUnalignedIoMmuDeviceAddressAndUnmaps (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS                                Status;
  EFI_NVM_EXPRESS_PASS_THRU_COMMAND_PACKET  Packet;
  EFI_NVM_EXPRESS_COMMAND                   Command;
  EFI_NVM_EXPRESS_COMPLETION                Completion;

  ResetMockController (512, 0);
  mMockIoMmuEnabled   = TRUE;
  mMockIoMmuMapOffset = 1;

  ZeroMem (&Packet, sizeof (Packet));
  ZeroMem (&Command, sizeof (Command));
  ZeroMem (&Completion, sizeof (Completion));

  Command.Cdw0.Opcode   = NVME_IO_READ_OPC;
  Command.Nsid          = MOCK_NAMESPACE_ID;
  Command.Cdw10         = 30;
  Command.Cdw12         = 0;
  Command.Flags         = CDW10_VALID | CDW12_VALID;
  Packet.NvmeCmd        = &Command;
  Packet.NvmeCompletion = &Completion;
  Packet.TransferBuffer = mTestBufferPages;
  Packet.TransferLength = 512;
  Packet.CommandTimeout = NVME_GENERIC_TIMEOUT;
  Packet.QueueType      = NVME_IO_QUEUE;

  Status = NvmePassThru (&mPrivate.NvmePassThruPpi, MOCK_NAMESPACE_ID, &Packet);
  UT_ASSERT_STATUS_EQUAL (Status, EFI_INVALID_PARAMETER);
  UT_ASSERT_EQUAL (mSubmissionCount, 0U);
  UT_ASSERT_EQUAL (mMockIoMmuMapCount, 1U);
  UT_ASSERT_EQUAL (mMockIoMmuUnmapCount, 1U);

  return UNIT_TEST_PASSED;
}

/**
  Verify that aligned Recovery Block I/O reads continue to transfer directly
  into the caller buffer without bounce buffering.

  @param[in]  Context  Unit test context.

  @retval UNIT_TEST_PASSED  The test passed.
**/
STATIC
UNIT_TEST_STATUS
EFIAPI
TestBlockIoAlignedReadUsesDirectTransfer (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS  Status;
  UINT8       *Base;
  UINTN       Offsets[4];
  UINTN       Lengths[2];
  UINTN       Version;
  UINTN       LenIndex;
  UINTN       OffIndex;
  UINTN       Offset;
  UINTN       Length;

  Offsets[0] = 0;
  Offsets[1] = 8;
  Offsets[2] = 0xE00;
  Offsets[3] = 0xFF8;
  Lengths[0] = 512;
  Lengths[1] = 8704;
  Base       = (UINT8 *)mTestBufferPages;

  for (Version = 1; Version <= 2; Version++) {
    for (LenIndex = 0; LenIndex < ARRAY_SIZE (Lengths); LenIndex++) {
      for (OffIndex = 0; OffIndex < ARRAY_SIZE (Offsets); OffIndex++) {
        Offset = Offsets[OffIndex];
        Length = Lengths[LenIndex];

        ResetMockController (512, 0);
        SetMem (Base, MOCK_DATA_PAGES * EFI_PAGE_SIZE, MOCK_CANARY_BYTE);

        if (Version == 1) {
          Status = NvmeBlockIoPeimReadBlocks (
                     NULL,
                     &mPrivate.BlkIoPpi,
                     1,
                     64,
                     Length,
                     Base + Offset
                     );
        } else {
          Status = NvmeBlockIoPeimReadBlocks2 (
                     NULL,
                     &mPrivate.BlkIo2Ppi,
                     1,
                     64,
                     Length,
                     Base + Offset
                     );
        }

        UT_ASSERT_NOT_EFI_ERROR (Status);
        UT_ASSERT_EQUAL (mInvalidPrpCount, 0U);
        UT_ASSERT_EQUAL (mSubmissionCount, 1U);
        UT_ASSERT_EQUAL (mFirstPrp1, (UINT64)(UINTN)(Base + Offset));
        UT_ASSERT_TRUE (
          VerifyReadBufferAndCanaries (
            Base,
            MOCK_DATA_PAGES * EFI_PAGE_SIZE,
            Offset,
            Length,
            64,
            512
            )
          );
      }
    }
  }

  return UNIT_TEST_PASSED;
}

/**
  Verify that unaligned Recovery Block I/O and Block I/O 2 reads on 512-byte
  namespaces (including the FatReadDisk +511 pattern) succeed via an aligned
  bounce buffer.

  @param[in]  Context  Unit test context.

  @retval UNIT_TEST_PASSED  The test passed.
**/
STATIC
UNIT_TEST_STATUS
EFIAPI
TestBlockIoUnalignedRead512B (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS  Status;
  UINT8       *Base;
  UINTN       Offsets[6];
  UINTN       Lengths[3];
  UINTN       Version;
  UINTN       LenIndex;
  UINTN       OffIndex;
  UINTN       Offset;
  UINTN       Length;

  Offsets[0] = 1;
  Offsets[1] = 2;
  Offsets[2] = 3;
  Offsets[3] = 511;
  Offsets[4] = 0xE01;
  Offsets[5] = 0xFFE;
  Lengths[0] = 512;
  Lengths[1] = 4608;
  Lengths[2] = 8704;
  Base       = (UINT8 *)mTestBufferPages;

  for (Version = 1; Version <= 2; Version++) {
    for (LenIndex = 0; LenIndex < ARRAY_SIZE (Lengths); LenIndex++) {
      for (OffIndex = 0; OffIndex < ARRAY_SIZE (Offsets); OffIndex++) {
        Offset = Offsets[OffIndex];
        Length = Lengths[LenIndex];

        ResetMockController (512, 0);
        SetMem (Base, MOCK_DATA_PAGES * EFI_PAGE_SIZE, MOCK_CANARY_BYTE);

        if (Version == 1) {
          Status = NvmeBlockIoPeimReadBlocks (
                     NULL,
                     &mPrivate.BlkIoPpi,
                     1,
                     128,
                     Length,
                     Base + Offset
                     );
        } else {
          Status = NvmeBlockIoPeimReadBlocks2 (
                     NULL,
                     &mPrivate.BlkIo2Ppi,
                     1,
                     128,
                     Length,
                     Base + Offset
                     );
        }

        UT_ASSERT_NOT_EFI_ERROR (Status);
        UT_ASSERT_EQUAL (mInvalidPrpCount, 0U);
        UT_ASSERT_TRUE (mSubmissionCount >= 1U);
        UT_ASSERT_NOT_EQUAL (mFirstPrp1, (UINT64)(UINTN)(Base + Offset));
        UT_ASSERT_EQUAL ((UINTN)(mFirstPrp1 & (EFI_PAGE_SIZE - 1)), 0U);
        UT_ASSERT_TRUE (
          VerifyReadBufferAndCanaries (
            Base,
            MOCK_DATA_PAGES * EFI_PAGE_SIZE,
            Offset,
            Length,
            128,
            512
            )
          );
      }
    }
  }

  return UNIT_TEST_PASSED;
}

/**
  Verify unaligned multi-block reads on 4096-byte logical block namespaces.

  @param[in]  Context  Unit test context.

  @retval UNIT_TEST_PASSED  The test passed.
**/
STATIC
UNIT_TEST_STATUS
EFIAPI
TestBlockIoUnalignedRead4096B (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS  Status;
  UINT8       *Base;
  UINTN       Offset;
  UINTN       Length;

  Base   = (UINT8 *)mTestBufferPages;
  Offset = 3;
  Length = 3 * 4096;

  ResetMockController (4096, 0);
  SetMem (Base, MOCK_DATA_PAGES * EFI_PAGE_SIZE, MOCK_CANARY_BYTE);

  Status = NvmeBlockIoPeimReadBlocks2 (
             NULL,
             &mPrivate.BlkIo2Ppi,
             1,
             16,
             Length,
             Base + Offset
             );
  UT_ASSERT_NOT_EFI_ERROR (Status);
  UT_ASSERT_EQUAL (mInvalidPrpCount, 0U);
  UT_ASSERT_EQUAL (mSubmissionCount, 3U);
  UT_ASSERT_EQUAL ((UINTN)(mFirstPrp1 & (EFI_PAGE_SIZE - 1)), 0U);
  UT_ASSERT_TRUE (
    VerifyReadBufferAndCanaries (
      Base,
      MOCK_DATA_PAGES * EFI_PAGE_SIZE,
      Offset,
      Length,
      16,
      4096
      )
    );

  return UNIT_TEST_PASSED;
}

/**
  Verify unaligned multi-block reads when logical block size exceeds one page.

  @param[in]  Context  Unit test context.

  @retval UNIT_TEST_PASSED  The test passed.
**/
STATIC
UNIT_TEST_STATUS
EFIAPI
TestBlockIoUnalignedRead8192B (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS  Status;
  UINT8       *Base;
  UINTN       Offset;
  UINTN       Length;

  Base   = (UINT8 *)mTestBufferPages;
  Offset = 1;
  Length = 2 * 8192;

  ResetMockController (8192, 0);
  SetMem (Base, MOCK_DATA_PAGES * EFI_PAGE_SIZE, MOCK_CANARY_BYTE);

  Status = NvmeBlockIoPeimReadBlocks (
             NULL,
             &mPrivate.BlkIoPpi,
             1,
             8,
             Length,
             Base + Offset
             );
  UT_ASSERT_NOT_EFI_ERROR (Status);
  UT_ASSERT_EQUAL (mInvalidPrpCount, 0U);
  UT_ASSERT_EQUAL (mSubmissionCount, 2U);
  UT_ASSERT_EQUAL ((UINTN)(mFirstPrp1 & (EFI_PAGE_SIZE - 1)), 0U);
  UT_ASSERT_NOT_EQUAL (mFirstPrp2, 0ULL);
  UT_ASSERT_TRUE (
    VerifyReadBufferAndCanaries (
      Base,
      MOCK_DATA_PAGES * EFI_PAGE_SIZE,
      Offset,
      Length,
      8,
      8192
      )
    );

  return UNIT_TEST_PASSED;
}

/**
  Verify that transient read errors during bounce-buffered reads immediately
  reduce the transfer size on retry and complete cleanly.

  @param[in]  Context  Unit test context.

  @retval UNIT_TEST_PASSED  The test passed.
**/
STATIC
UNIT_TEST_STATUS
EFIAPI
TestBlockIoUnalignedReadRetryBackoff (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS  Status;
  UINT8       *Base;
  UINTN       Offset;
  UINTN       Length;

  Base   = (UINT8 *)mTestBufferPages;
  Offset = 1;
  Length = 8 * 512;

  ResetMockController (512, 0);
  SetMem (Base, MOCK_DATA_PAGES * EFI_PAGE_SIZE, MOCK_CANARY_BYTE);
  mFailRemaining = 1;

  Status = NvmeBlockIoPeimReadBlocks (
             NULL,
             &mPrivate.BlkIoPpi,
             1,
             40,
             Length,
             Base + Offset
             );
  UT_ASSERT_NOT_EFI_ERROR (Status);
  UT_ASSERT_EQUAL (mInvalidPrpCount, 0U);
  UT_ASSERT_EQUAL (mFirstTransferBlocks, 8U);
  UT_ASSERT_EQUAL (mLastTransferBlocks, 4U);
  UT_ASSERT_EQUAL (mSubmissionCount, 3U);
  UT_ASSERT_TRUE (
    VerifyReadBufferAndCanaries (
      Base,
      MOCK_DATA_PAGES * EFI_PAGE_SIZE,
      Offset,
      Length,
      40,
      512
      )
    );

  return UNIT_TEST_PASSED;
}

/**
  Verify that NvmeRead returns EFI_BAD_BUFFER_SIZE when MDTS yields zero
  maximum transfer blocks for the namespace block size.

  @param[in]  Context  Unit test context.

  @retval UNIT_TEST_PASSED  The test passed.
**/
STATIC
UNIT_TEST_STATUS
EFIAPI
TestBlockIoZeroMaxTransferBlocks (
  IN UNIT_TEST_CONTEXT  Context
  )
{
  EFI_STATUS  Status;

  //
  // Mdts = 1 with Mpsmin = 0 gives a max transfer size of 8192 bytes, which
  // is smaller than a 16384-byte logical block.
  //
  ResetMockController (16384, 1);

  Status = NvmeBlockIoPeimReadBlocks (
             NULL,
             &mPrivate.BlkIoPpi,
             1,
             0,
             16384,
             mTestBufferPages
             );
  UT_ASSERT_STATUS_EQUAL (Status, EFI_BAD_BUFFER_SIZE);
  UT_ASSERT_EQUAL (mSubmissionCount, 0U);

  return UNIT_TEST_PASSED;
}

/**
  Initialize the unit test framework, register test suites, and run all tests.

  @retval EFI_SUCCESS  All tests executed.
  @retval Others       Framework initialization failed.
**/
STATIC
EFI_STATUS
EFIAPI
UefiTestMain (
  VOID
  )
{
  EFI_STATUS                  Status;
  UNIT_TEST_FRAMEWORK_HANDLE  Framework;
  UNIT_TEST_SUITE_HANDLE      PassThruSuite;
  UNIT_TEST_SUITE_HANDLE      BlockIoSuite;

  Framework        = NULL;
  mDmaPool         = AllocatePages (NVME_MEM_MAX_PAGES);
  mTestBufferPages = AllocatePages (MOCK_DATA_PAGES);
  if ((mDmaPool == NULL) || (mTestBufferPages == NULL)) {
    Status = EFI_OUT_OF_RESOURCES;
    goto Exit;
  }

  Status = InitUnitTestFramework (
             &Framework,
             UNIT_TEST_APP_NAME,
             gEfiCallerBaseName,
             UNIT_TEST_APP_VERSION
             );
  if (EFI_ERROR (Status)) {
    goto Exit;
  }

  Status = CreateUnitTestSuite (
             &PassThruSuite,
             Framework,
             "NvmExpressPei PassThru Alignment Tests",
             "NvmExpressPei.PassThru",
             NULL,
             NULL
             );
  if (EFI_ERROR (Status)) {
    goto Exit;
  }

  Status = CreateUnitTestSuite (
             &BlockIoSuite,
             Framework,
             "NvmExpressPei BlockIo Alignment Tests",
             "NvmExpressPei.BlockIo",
             NULL,
             NULL
             );
  if (EFI_ERROR (Status)) {
    goto Exit;
  }

  AddTestCase (
    PassThruSuite,
    "Reject non-DWORD-aligned PRP1 without IOMMU",
    "RejectUnalignedNoIoMmu",
    TestPassThruRejectsUnalignedPrp1WithoutIoMmu,
    NULL,
    NULL,
    NULL
    );
  AddTestCase (
    PassThruSuite,
    "Accept DWORD-aligned PRP1 without IOMMU",
    "AcceptAlignedNoIoMmu",
    TestPassThruAcceptsDwordAlignedPrp1,
    NULL,
    NULL,
    NULL
    );
  AddTestCase (
    PassThruSuite,
    "Reject non-DWORD-aligned IOMMU device address and unmap",
    "RejectUnalignedIoMmu",
    TestPassThruRejectsUnalignedIoMmuDeviceAddressAndUnmaps,
    NULL,
    NULL,
    NULL
    );

  AddTestCase (
    BlockIoSuite,
    "Aligned BlockIo reads transfer directly",
    "AlignedDirect",
    TestBlockIoAlignedReadUsesDirectTransfer,
    NULL,
    NULL,
    NULL
    );
  AddTestCase (
    BlockIoSuite,
    "Unaligned 512-byte BlockIo reads use bounce buffer",
    "Unaligned512B",
    TestBlockIoUnalignedRead512B,
    NULL,
    NULL,
    NULL
    );
  AddTestCase (
    BlockIoSuite,
    "Unaligned 4096-byte BlockIo reads use bounce buffer",
    "Unaligned4096B",
    TestBlockIoUnalignedRead4096B,
    NULL,
    NULL,
    NULL
    );
  AddTestCase (
    BlockIoSuite,
    "Unaligned 8192-byte BlockIo reads use multi-page bounce buffer",
    "Unaligned8192B",
    TestBlockIoUnalignedRead8192B,
    NULL,
    NULL,
    NULL
    );
  AddTestCase (
    BlockIoSuite,
    "Bounce-buffered read halves block count on retry",
    "UnalignedRetryBackoff",
    TestBlockIoUnalignedReadRetryBackoff,
    NULL,
    NULL,
    NULL
    );
  AddTestCase (
    BlockIoSuite,
    "Zero max transfer blocks returns EFI_BAD_BUFFER_SIZE",
    "ZeroMaxTransferBlocks",
    TestBlockIoZeroMaxTransferBlocks,
    NULL,
    NULL,
    NULL
    );

  Status = RunAllTestSuites (Framework);

Exit:
  if (Framework != NULL) {
    FreeUnitTestFramework (Framework);
  }

  if (mTestBufferPages != NULL) {
    FreePages (mTestBufferPages, MOCK_DATA_PAGES);
    mTestBufferPages = NULL;
  }

  if (mDmaPool != NULL) {
    FreePages (mDmaPool, NVME_MEM_MAX_PAGES);
    mDmaPool = NULL;
  }

  return Status;
}

///
/// Avoid ECC error for function name that starts with lower case letter
///
#define NvmExpressPeiUnitTestMain  main

/**
  Standard POSIX C entry point for host based unit test execution.

  @param[in]  Argc  Number of arguments.
  @param[in]  Argv  Array of pointers to arguments.

  @retval 0  Success.
**/
INT32
NvmExpressPeiUnitTestMain (
  IN INT32  Argc,
  IN CHAR8  *Argv[]
  )
{
  UefiTestMain ();
  return 0;
}
