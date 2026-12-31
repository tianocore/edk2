/** @file
  Host based unit tests for IScsiProto.c.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Library/GoogleTestLib.h>

extern "C" {
  #include <Uefi.h>
  #include <Library/BaseLib.h>
  #include <Library/BaseMemoryLib.h>
  #include <Library/MemoryAllocationLib.h>
  #include <Library/UefiBootServicesTableLib.h>
  #include "../IScsiImpl.h"
}

namespace {
constexpr UINT32  IN_DATA_LEN = 16;

//
// The PDU header returned by the first TcpIoReceive() call, and the data
// segment buffer requested by the second one.
//
ISCSI_SCSI_DATA_IN  mDataInHeader;
UINTN               mTcpIoReceiveCount;
UINT8               *mDataSegBuffer;
UINT32              mDataSegLen;

EFI_STATUS
EFIAPI
HostFreePool (
  IN VOID  *Buffer
  )
{
  FreePool (Buffer);
  return EFI_SUCCESS;
}
} // namespace

extern "C" {
  EFI_STATUS
  EFIAPI
  TcpIoReceive (
    IN OUT TCP_IO     *TcpIo,
    IN     NET_BUF    *Packet,
    IN     BOOLEAN    AsyncMode,
    IN     EFI_EVENT  Timeout       OPTIONAL
    )
  {
    UINT8  *Buffer;

    mTcpIoReceiveCount++;
    Buffer = NetbufGetByte (Packet, 0, NULL);

    if (mTcpIoReceiveCount == 1) {
      if ((Buffer == NULL) || (Packet->TotalSize != sizeof (mDataInHeader))) {
        return EFI_DEVICE_ERROR;
      }

      CopyMem (Buffer, &mDataInHeader, sizeof (mDataInHeader));
    } else {
      //
      // Only record the buffer. Without the length check it may be outside the
      // caller's buffer, so do not write to it.
      //
      mDataSegBuffer = Buffer;
      mDataSegLen    = Packet->TotalSize;
    }

    return EFI_SUCCESS;
  }

  //
  // Link dependencies of IScsiProto.c that the tested paths do not use.
  //
  EFI_STATUS
  EFIAPI
  TcpIoCreateSocket (
    IN EFI_HANDLE          Image,
    IN EFI_HANDLE          Controller,
    IN UINT8               TcpVersion,
    IN TCP_IO_CONFIG_DATA  *ConfigData,
    OUT TCP_IO             *TcpIo
    )
  {
    return EFI_UNSUPPORTED;
  }

  VOID
  EFIAPI
  TcpIoDestroySocket (
    IN TCP_IO  *TcpIo
    )
  {
  }

  EFI_STATUS
  EFIAPI
  TcpIoConnect (
    IN OUT TCP_IO     *TcpIo,
    IN     EFI_EVENT  Timeout        OPTIONAL
    )
  {
    return EFI_UNSUPPORTED;
  }

  VOID
  EFIAPI
  TcpIoReset (
    IN OUT TCP_IO  *TcpIo
    )
  {
  }

  EFI_STATUS
  EFIAPI
  TcpIoTransmit (
    IN TCP_IO   *TcpIo,
    IN NET_BUF  *Packet
    )
  {
    return EFI_UNSUPPORTED;
  }

  EFI_STATUS
  IScsiCHAPOnRspReceived (
    IN ISCSI_CONNECTION  *Conn
    )
  {
    return EFI_UNSUPPORTED;
  }

  EFI_STATUS
  IScsiCHAPToSendReq (
    IN      ISCSI_CONNECTION  *Conn,
    IN OUT  NET_BUF           *Pdu
    )
  {
    return EFI_UNSUPPORTED;
  }

  EFI_STATUS
  IScsiDns4 (
    IN     EFI_HANDLE                   Image,
    IN     EFI_HANDLE                   Controller,
    IN OUT ISCSI_SESSION_CONFIG_NVDATA  *NvData
    )
  {
    return EFI_UNSUPPORTED;
  }

  EFI_STATUS
  IScsiDns6 (
    IN     EFI_HANDLE                   Image,
    IN     EFI_HANDLE                   Controller,
    IN OUT ISCSI_SESSION_CONFIG_NVDATA  *NvData
    )
  {
    return EFI_UNSUPPORTED;
  }

  UINTN
  IScsiNetNtoi (
    IN     CHAR8  *Str
    )
  {
    return 0;
  }
}

class IScsiReceivePduTest : public ::testing::Test {
protected:
  ISCSI_CONNECTION Conn;
  ISCSI_IN_BUFFER_CONTEXT Context;
  UINT8 InData[IN_DATA_LEN];
  NET_BUF *Pdu;
  EFI_FREE_POOL SavedFreePool;

  void
  SetUp (
    ) override
  {
    ZeroMem (&Conn, sizeof (Conn));
    ZeroMem (InData, sizeof (InData));
    ZeroMem (&mDataInHeader, sizeof (mDataInHeader));
    Context.InData     = InData;
    Context.InDataLen  = sizeof (InData);
    Pdu                = NULL;
    mTcpIoReceiveCount = 0;
    mDataSegBuffer     = NULL;
    mDataSegLen        = 0;

    //
    // NetLib frees the net buffer blocks with gBS->FreePool(), which does
    // nothing in UnitTestUefiBootServicesTableLib.
    //
    SavedFreePool = gBS->FreePool;
    gBS->FreePool = HostFreePool;
  }

  void
  TearDown (
    ) override
  {
    if (Pdu != NULL) {
      NetbufFree (Pdu);
    }

    gBS->FreePool = SavedFreePool;
  }

  //
  // Receive a Data-In PDU with the given buffer offset and data segment length.
  //
  EFI_STATUS
  ReceiveDataIn (
    IN UINT32  InDataOffset,
    IN UINT32  Len
    )
  {
    ISCSI_SET_OPCODE (&mDataInHeader, ISCSI_OPCODE_SCSI_DATA_IN, 0);
    ISCSI_SET_DATASEG_LEN (&mDataInHeader, Len);
    mDataInHeader.BufferOffset = HTONL (InDataOffset);

    return IScsiReceivePdu (&Conn, &Pdu, &Context, FALSE, FALSE, NULL);
  }
};

//
// InDataOffset + Len wraps to 4, which is within the caller's buffer.
//
TEST_F (IScsiReceivePduTest, RejectsDataInWhenOffsetPlusLengthWraps) {
  EXPECT_EQ (ReceiveDataIn (0xFFFFFFFC, 8), EFI_PROTOCOL_ERROR);
  EXPECT_EQ (mTcpIoReceiveCount, (UINTN)1);
}

TEST_F (IScsiReceivePduTest, AcceptsDataInEndingAtBufferEnd) {
  EXPECT_EQ (ReceiveDataIn (IN_DATA_LEN - 8, 8), EFI_SUCCESS);
  EXPECT_EQ (mTcpIoReceiveCount, (UINTN)2);
  EXPECT_EQ (mDataSegBuffer, InData + IN_DATA_LEN - 8);
  EXPECT_EQ (mDataSegLen, (UINT32)8);
}

TEST_F (IScsiReceivePduTest, RejectsDataInEndingPastBufferEnd) {
  EXPECT_EQ (ReceiveDataIn (IN_DATA_LEN - 7, 8), EFI_PROTOCOL_ERROR);
  EXPECT_EQ (mTcpIoReceiveCount, (UINTN)1);
}
