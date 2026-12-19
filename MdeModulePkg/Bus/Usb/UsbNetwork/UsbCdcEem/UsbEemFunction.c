/** @file
  This file contains code for USB Ethernet Emulation Model (EEM)
  endpoint lookup, transfer operations, and framing.

  Copyright (c) 2026, Google LLC. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include "UsbCdcEem.h"

// Sentinel CRC for EEM frames sent with CRC calculation disabled (bmCRC = 0)
STATIC CONST UINT8  mDeadBeefCrc[USB_EEM_CRC_SIZE] = { 0xDE, 0xAD, 0xBE, 0xEF };

/**
  Get USB Bulk IN and Bulk OUT endpoints for EEM interface.

  @param[in]      UsbIo         A pointer to the EFI_USB_IO_PROTOCOL instance.
  @param[in, out] UsbEthDriver  A pointer to the USB_ETHERNET_DRIVER instance.

  @retval EFI_SUCCESS           Endpoints located successfully.
  @retval EFI_DEVICE_ERROR      Required bulk endpoints not found.
**/
EFI_STATUS
GetEndpoint (
  IN      EFI_USB_IO_PROTOCOL  *UsbIo,
  IN OUT  USB_ETHERNET_DRIVER  *UsbEthDriver
  )
{
  EFI_STATUS                    Status;
  UINT8                         Index;
  EFI_USB_INTERFACE_DESCRIPTOR  Interface;
  EFI_USB_ENDPOINT_DESCRIPTOR   Endpoint;

  Status = UsbIo->UsbGetInterfaceDescriptor (UsbIo, &Interface);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  for (Index = 0; Index < Interface.NumEndpoints; Index++) {
    Status = UsbIo->UsbGetEndpointDescriptor (UsbIo, Index, &Endpoint);
    if (EFI_ERROR (Status)) {
      continue;
    }

    if ((Endpoint.Attributes & (BIT0 | BIT1)) == USB_ENDPOINT_BULK) {
      if ((Endpoint.EndpointAddress & BIT7) != 0) {
        UsbEthDriver->BulkInEndpoint = Endpoint.EndpointAddress;
      } else {
        UsbEthDriver->BulkOutEndpoint      = Endpoint.EndpointAddress;
        UsbEthDriver->BulkOutMaxPacketSize = Endpoint.MaxPacketSize;
      }
    }
  }

  if ((UsbEthDriver->BulkInEndpoint == 0) || (UsbEthDriver->BulkOutEndpoint == 0)) {
    return EFI_DEVICE_ERROR;
  }

  return EFI_SUCCESS;
}

/**
  Mix a byte array into an FNV-1a 64-bit hash state.

  @param[in] Hash    Current hash state.
  @param[in] Data    Pointer to bytes to mix.
  @param[in] Length  Number of bytes in Data.

  @return Updated 64-bit FNV-1a hash state.
**/
STATIC
UINT64
Fnv1aMixBytes (
  IN UINT64       Hash,
  IN CONST UINT8  *Data,
  IN UINTN        Length
  )
{
  UINTN  Index;

  for (Index = 0; Index < Length; Index++) {
    Hash ^= (UINT64)Data[Index];
    Hash  = MultU64x64 (Hash, 0x00000100000001B3ULL);
  }

  return Hash;
}

/**
  Derive a deterministic locally-administered unicast MAC address for an EEM
  controller and cache it in UsbEthDriver->MacAddress.

  USB CDC EEM 1.0 defines no functional descriptor carrying a factory MAC
  address. Hash the device VID/PID/revision, interface number, and USB serial
  string (falling back to ControllerHandle when no serial descriptor exists)
  so multiple EEM interfaces receive distinct, collision-resistant MACs.

  @param[in]      UsbIo         A pointer to the EFI_USB_IO_PROTOCOL instance.
  @param[in, out] UsbEthDriver  A pointer to the USB_ETHERNET_DRIVER instance.
**/
VOID
InitUsbEthMacAddress (
  IN      EFI_USB_IO_PROTOCOL  *UsbIo,
  IN OUT  USB_ETHERNET_DRIVER  *UsbEthDriver
  )
{
  EFI_STATUS                 Status;
  EFI_USB_DEVICE_DESCRIPTOR  DevDesc;
  CHAR16                     *SerialStr;
  UINT64                     Hash;
  UINT64                     HandleVal;
  UINTN                      Index;
  BOOLEAN                    NonZero;

  ZeroMem (&UsbEthDriver->MacAddress, sizeof (EFI_MAC_ADDRESS));
  Hash      = 0xCBF29CE484222325ULL;
  SerialStr = NULL;

  Status = UsbIo->UsbGetDeviceDescriptor (UsbIo, &DevDesc);
  if (!EFI_ERROR (Status)) {
    Hash = Fnv1aMixBytes (Hash, (CONST UINT8 *)&DevDesc.IdVendor, sizeof (DevDesc.IdVendor));
    Hash = Fnv1aMixBytes (Hash, (CONST UINT8 *)&DevDesc.IdProduct, sizeof (DevDesc.IdProduct));
    Hash = Fnv1aMixBytes (Hash, (CONST UINT8 *)&DevDesc.BcdDevice, sizeof (DevDesc.BcdDevice));

    if (DevDesc.StrSerialNumber != 0) {
      Status = UsbIo->UsbGetStringDescriptor (
                        UsbIo,
                        0x0409,
                        DevDesc.StrSerialNumber,
                        &SerialStr
                        );
      if (!EFI_ERROR (Status) && (SerialStr != NULL)) {
        Hash = Fnv1aMixBytes (
                 Hash,
                 (CONST UINT8 *)SerialStr,
                 StrSize (SerialStr)
                 );
        FreePool (SerialStr);
        SerialStr = NULL;
      } else {
        HandleVal = (UINT64)(UINTN)UsbEthDriver->ControllerHandle;
        Hash      = Fnv1aMixBytes (Hash, (CONST UINT8 *)&HandleVal, sizeof (HandleVal));
      }
    } else {
      HandleVal = (UINT64)(UINTN)UsbEthDriver->ControllerHandle;
      Hash      = Fnv1aMixBytes (Hash, (CONST UINT8 *)&HandleVal, sizeof (HandleVal));
    }
  } else {
    HandleVal = (UINT64)(UINTN)UsbEthDriver->ControllerHandle;
    Hash      = Fnv1aMixBytes (Hash, (CONST UINT8 *)&HandleVal, sizeof (HandleVal));
  }

  Hash = Fnv1aMixBytes (
           Hash,
           &UsbEthDriver->NumOfInterface,
           sizeof (UsbEthDriver->NumOfInterface)
           );

  NonZero = FALSE;
  for (Index = 0; Index < 6; Index++) {
    UsbEthDriver->MacAddress.Addr[Index] = (UINT8)RShiftU64 (Hash, Index * 8);
    if ((Index > 0) && (UsbEthDriver->MacAddress.Addr[Index] != 0)) {
      NonZero = TRUE;
    }
  }

  // Enforce unicast (bit 0 = 0) and locally administered (bit 1 = 1).
  UsbEthDriver->MacAddress.Addr[0] =
    (UINT8)((UsbEthDriver->MacAddress.Addr[0] & ~BIT0) | BIT1);
  if (!NonZero) {
    UsbEthDriver->MacAddress.Addr[5] = 0x01;
  }
}

/**
  Transmit an EEM encapsulated packet over the Bulk OUT pipe.

  @param[in]      Cdb           A pointer to the command descriptor block.
  @param[in]      This          A pointer to the EDKII_USB_ETHERNET_PROTOCOL instance.
  @param[in]      Packet        A pointer to the raw Ethernet packet to transmit.
  @param[in, out] PacketLength  A pointer to the length of the packet.

  @retval EFI_SUCCESS           The transfer executed successfully.
  @retval EFI_BAD_BUFFER_SIZE   Packet exceeds maximum supported frame size.
  @retval other                 Error returned by USB Bulk transfer.
**/
EFI_STATUS
EFIAPI
UsbEthEemTransmit (
  IN      PXE_CDB                      *Cdb,
  IN      EDKII_USB_ETHERNET_PROTOCOL  *This,
  IN      VOID                         *Packet,
  IN OUT  UINTN                        *PacketLength
  )
{
  EFI_STATUS           Status;
  USB_ETHERNET_DRIVER  *UsbEthDriver;
  UINT32               TransStatus;
  UINTN                EemLength;
  UINT16               EemHeader;

  if ((This == NULL) || (Packet == NULL) || (PacketLength == NULL)) {
    return EFI_INVALID_PARAMETER;
  }

  UsbEthDriver = USB_ETHERNET_DEV_FROM_THIS (This);

  if (*PacketLength >
      (USB_EEM_MAX_PACKET_SIZE - USB_EEM_HEADER_SIZE - USB_EEM_CRC_SIZE))
  {
    return EFI_BAD_BUFFER_SIZE;
  }

  if (UsbEthDriver->BulkOutEndpoint == 0) {
    Status = GetEndpoint (UsbEthDriver->UsbIo, UsbEthDriver);
    if (EFI_ERROR (Status)) {
      return Status;
    }
  }

  // Construct 16-bit EEM Header: bmType = 0 (Data), bmCRC = 0 (Sentinel), Length = PacketLength + CRC
  EemHeader = (UINT16)(*PacketLength + USB_EEM_CRC_SIZE);
  CopyMem (UsbEthDriver->BulkBuffer, &EemHeader, sizeof (UINT16));

  // Copy Ethernet Frame payload
  CopyMem (UsbEthDriver->BulkBuffer + USB_EEM_HEADER_SIZE, Packet, *PacketLength);

  // Append Sentinel CRC in big-endian byte order (0xDE, 0xAD, 0xBE, 0xEF)
  CopyMem (
    UsbEthDriver->BulkBuffer + USB_EEM_HEADER_SIZE + *PacketLength,
    mDeadBeefCrc,
    sizeof (mDeadBeefCrc)
    );

  EemLength = *PacketLength + USB_EEM_HEADER_SIZE + USB_EEM_CRC_SIZE;

  //
  // Per USB CDC EEM 1.0 Section 5.1.2.1, append a 2-byte Zero-Length EEM
  // Packet (0x0000) when the transfer length is an exact multiple of the
  // Bulk OUT endpoint wMaxPacketSize so the peer detects transfer end.
  //
  if ((UsbEthDriver->BulkOutMaxPacketSize != 0) &&
      ((EemLength % UsbEthDriver->BulkOutMaxPacketSize) == 0))
  {
    UsbEthDriver->BulkBuffer[EemLength]     = 0;
    UsbEthDriver->BulkBuffer[EemLength + 1] = 0;
    EemLength                              += USB_EEM_HEADER_SIZE;
  }

  Status = UsbEthDriver->UsbIo->UsbBulkTransfer (
                                  UsbEthDriver->UsbIo,
                                  UsbEthDriver->BulkOutEndpoint,
                                  UsbEthDriver->BulkBuffer,
                                  &EemLength,
                                  USB_ETHERNET_TRANSFER_TIMEOUT,
                                  &TransStatus
                                  );
  if (EFI_ERROR (Status)) {
    DEBUG ((
      DEBUG_ERROR,
      "UsbCdcEem: Bulk transmit failed: %r (TransStatus=0x%x)\n",
      Status,
      TransStatus
      ));
  }

  return Status;
}

/**
  Receive an EEM encapsulated packet over the Bulk IN pipe.

  @param[in]      Cdb            A pointer to the command descriptor block.
  @param[in]      This           A pointer to the EDKII_USB_ETHERNET_PROTOCOL instance.
  @param[in, out] Packet         A pointer to the receive buffer.
  @param[in, out] PacketLength   A pointer to the received packet length.

  @retval EFI_SUCCESS            A valid Ethernet payload was extracted.
  @retval EFI_BUFFER_TOO_SMALL   Caller buffer is smaller than the received frame.
  @retval EFI_INVALID_PARAMETER  Packet or PacketLength is NULL.
  @retval EFI_NOT_READY          No payload, CRC mismatch, or non-data packet encountered.
**/
EFI_STATUS
EFIAPI
UsbEthEemReceive (
  IN     PXE_CDB                      *Cdb,
  IN     EDKII_USB_ETHERNET_PROTOCOL  *This,
  IN OUT VOID                         *Packet,
  IN OUT UINTN                        *PacketLength
  )
{
  EFI_STATUS           Status;
  USB_ETHERNET_DRIVER  *UsbEthDriver;
  UINT32               TransStatus;
  UINT16               Header;
  UINT16               CmdCode;
  UINT16               CmdDataLen;
  UINTN                CmdTotalLen;
  UINT16               PayloadLen;
  BOOLEAN              CrcCalculated;
  UINT32               ReceivedCrc;
  UINT32               ComputedCrc;
  UINTN                BulkDataLength;
  UINTN                FrameLength;
  UINTN                NextOffset;

  if ((This == NULL) || (Packet == NULL) || (PacketLength == NULL)) {
    return EFI_INVALID_PARAMETER;
  }

  UsbEthDriver = USB_ETHERNET_DEV_FROM_THIS (This);

  if (UsbEthDriver->BulkInEndpoint == 0) {
    Status = GetEndpoint (UsbEthDriver->UsbIo, UsbEthDriver);
    if (EFI_ERROR (Status)) {
      return EFI_NOT_READY;
    }
  }

  //
  // If all packets from the previous bulk transfer have been consumed, read a new transfer.
  //
  if (UsbEthDriver->BulkRxCurrentOffset >= UsbEthDriver->BulkRxTotalBytes) {
    UsbEthDriver->BulkRxCurrentOffset = 0;
    UsbEthDriver->BulkRxTotalBytes    = 0;
    BulkDataLength                    = sizeof (UsbEthDriver->BulkRxBuffer);

    Status = UsbEthDriver->UsbIo->UsbBulkTransfer (
                                    UsbEthDriver->UsbIo,
                                    UsbEthDriver->BulkInEndpoint,
                                    UsbEthDriver->BulkRxBuffer,
                                    &BulkDataLength,
                                    USB_ETHERNET_BULK_TIMEOUT,
                                    &TransStatus
                                    );
    if (EFI_ERROR (Status) || (BulkDataLength < USB_EEM_HEADER_SIZE)) {
      return EFI_NOT_READY;
    }

    UsbEthDriver->BulkRxTotalBytes = BulkDataLength;
  }

  //
  // Unpack EEM packets from the staging buffer.
  //
  while ((UsbEthDriver->BulkRxCurrentOffset + USB_EEM_HEADER_SIZE) <=
         UsbEthDriver->BulkRxTotalBytes)
  {
    CopyMem (
      &Header,
      UsbEthDriver->BulkRxBuffer + UsbEthDriver->BulkRxCurrentOffset,
      sizeof (UINT16)
      );

    //
    // EEM Command Packet (Bit 15 == 1)
    //
    if ((Header & BIT15) != 0) {
      CmdCode = (Header >> 11) & 0x07;
      if ((CmdCode == 0) || (CmdCode == 1)) {
        // Echo (0) or Echo Response (1) has length in bits [10:0]
        CmdDataLen  = Header & 0x07FF;
        CmdTotalLen = USB_EEM_HEADER_SIZE + CmdDataLen;
      } else {
        // Suspend Hint, Response Hint, Response Complete Hint, Tickle have no data
        CmdTotalLen = USB_EEM_HEADER_SIZE;
      }

      if (UsbEthDriver->BulkRxCurrentOffset + CmdTotalLen >
          UsbEthDriver->BulkRxTotalBytes)
      {
        UsbEthDriver->BulkRxCurrentOffset = UsbEthDriver->BulkRxTotalBytes;
        return EFI_NOT_READY;
      }

      UsbEthDriver->BulkRxCurrentOffset += CmdTotalLen;
      continue;
    }

    //
    // Zero-Length EEM Packet (bmType == 0, Length == 0) has no payload or CRC
    //
    if (Header == 0) {
      UsbEthDriver->BulkRxCurrentOffset += USB_EEM_HEADER_SIZE;
      continue;
    }

    //
    // EEM Data Packet (Bit 15 == 0)
    //
    CrcCalculated = (Header & BIT14) != 0;
    PayloadLen    = Header & 0x3FFF;

    // Validate boundaries: PayloadLen must cover at least the 14-byte Ethernet
    // MAC header plus 4-byte EEM CRC, and the packet must fit in the buffer.
    if ((PayloadLen < (USB_ETHERNET_MIN_FRAME_SIZE + USB_EEM_CRC_SIZE)) ||
        (UsbEthDriver->BulkRxCurrentOffset + USB_EEM_HEADER_SIZE + PayloadLen >
         UsbEthDriver->BulkRxTotalBytes))
    {
      // Corrupted or truncated EEM packet; flush remaining buffer
      UsbEthDriver->BulkRxCurrentOffset = UsbEthDriver->BulkRxTotalBytes;
      return EFI_NOT_READY;
    }

    NextOffset = UsbEthDriver->BulkRxCurrentOffset + USB_EEM_HEADER_SIZE +
                 PayloadLen;

    // Extract trailing 4-byte CRC
    CopyMem (
      &ReceivedCrc,
      UsbEthDriver->BulkRxBuffer + UsbEthDriver->BulkRxCurrentOffset + USB_EEM_HEADER_SIZE + PayloadLen - USB_EEM_CRC_SIZE,
      sizeof (UINT32)
      );

    if (CrcCalculated) {
      // Mode 1: Standard IEEE 802.3 Ethernet CRC-32
      Status = gBS->CalculateCrc32 (
                      UsbEthDriver->BulkRxBuffer + UsbEthDriver->BulkRxCurrentOffset + USB_EEM_HEADER_SIZE,
                      PayloadLen - USB_EEM_CRC_SIZE,
                      &ComputedCrc
                      );
      if (EFI_ERROR (Status) || (ReceivedCrc != ComputedCrc)) {
        DEBUG ((DEBUG_WARN, "UsbCdcEem: CRC-32 verification failed (%r)\n", Status));
        UsbEthDriver->BulkRxCurrentOffset = NextOffset;
        continue;
      }
    } else {
      // Mode 0: Sentinel 0xDEADBEEF in big-endian network byte order
      if (SwapBytes32 (ReceivedCrc) != USB_EEM_SENTINEL_CRC) {
        DEBUG ((
          DEBUG_WARN,
          "UsbCdcEem: Invalid EEM Sentinel CRC 0x%08x\n",
          SwapBytes32 (ReceivedCrc)
          ));
        UsbEthDriver->BulkRxCurrentOffset = NextOffset;
        continue;
      }
    }

    FrameLength = PayloadLen - USB_EEM_CRC_SIZE;

    //
    // Discard oversized frames when the caller's buffer is too small so
    // non-retrying NetworkCommon polling does not stall on the same packet.
    //
    if (*PacketLength < FrameLength) {
      *PacketLength                     = FrameLength;
      UsbEthDriver->BulkRxCurrentOffset = NextOffset;
      return EFI_BUFFER_TOO_SMALL;
    }

    CopyMem (
      Packet,
      UsbEthDriver->BulkRxBuffer + UsbEthDriver->BulkRxCurrentOffset + USB_EEM_HEADER_SIZE,
      FrameLength
      );
    *PacketLength = FrameLength;

    // Advance offset for the next Receive call
    UsbEthDriver->BulkRxCurrentOffset = NextOffset;
    return EFI_SUCCESS;
  }

  // All bytes in staging buffer processed
  UsbEthDriver->BulkRxCurrentOffset = UsbEthDriver->BulkRxTotalBytes;
  return EFI_NOT_READY;
}

/**
  Interrupt polling stub for EEM (EEM utilizes in-band bulk transfers).

  @param[in] This                Protocol instance pointer.
  @param[in] IsNewTransfer       Transfer type indicator.
  @param[in] PollingInterval     Polling interval.
  @param[in] Request             Device request pointer.

  @retval EFI_SUCCESS            Always returns success.
**/
EFI_STATUS
EFIAPI
UsbEthEemInterrupt (
  IN EDKII_USB_ETHERNET_PROTOCOL  *This,
  IN BOOLEAN                      IsNewTransfer,
  IN UINTN                        PollingInterval,
  IN EFI_USB_DEVICE_REQUEST       *Request
  )
{
  if (IsNewTransfer && (Request != NULL)) {
    Request->Request = USB_CDC_NETWORK_CONNECTION;
    Request->Value   = NETWORK_CONNECTED;
  }

  return EFI_SUCCESS;
}

/**
  Return the locally administered MAC address derived for this EEM interface.

  @param[in]  This          Protocol instance pointer.
  @param[out] MacAddress    Pointer to MAC address buffer.

  @retval EFI_SUCCESS       MAC address populated.
**/
EFI_STATUS
EFIAPI
GetUsbEthMacAddress (
  IN  EDKII_USB_ETHERNET_PROTOCOL  *This,
  OUT EFI_MAC_ADDRESS              *MacAddress
  )
{
  USB_ETHERNET_DRIVER  *UsbEthDriver;

  if ((This == NULL) || (MacAddress == NULL)) {
    return EFI_INVALID_PARAMETER;
  }

  UsbEthDriver = USB_ETHERNET_DEV_FROM_THIS (This);
  CopyMem (MacAddress, &UsbEthDriver->MacAddress, sizeof (EFI_MAC_ADDRESS));
  return EFI_SUCCESS;
}

/**
  Provide maximum bulk transfer segment bounds.

  @param[in]  This          Protocol instance pointer.
  @param[out] BulkSize      Pointer to bulk size buffer.

  @retval EFI_SUCCESS       Bulk size populated.
**/
EFI_STATUS
EFIAPI
UsbEthEemBulkSize (
  IN  EDKII_USB_ETHERNET_PROTOCOL  *This,
  OUT UINTN                        *BulkSize
  )
{
  if ((This == NULL) || (BulkSize == NULL)) {
    return EFI_INVALID_PARAMETER;
  }

  *BulkSize = USB_EEM_MAX_PACKET_SIZE;
  return EFI_SUCCESS;
}

/**
  Retrieve USB CDC Header Functional Descriptor (unsupported in CDC EEM).

  @param[in]  This                    A pointer to the EDKII_USB_ETHERNET_PROTOCOL instance.
  @param[out] UsbHeaderFunDescriptor  A pointer to the header functional descriptor.

  @retval EFI_UNSUPPORTED             CDC EEM defines no functional descriptors.

**/
EFI_STATUS
EFIAPI
GetUsbHeaderFunDescriptor (
  IN  EDKII_USB_ETHERNET_PROTOCOL  *This,
  OUT USB_HEADER_FUN_DESCRIPTOR    *UsbHeaderFunDescriptor
  )
{
  return EFI_UNSUPPORTED;
}

/**
  Retrieve USB CDC Union Functional Descriptor (unsupported in CDC EEM).

  @param[in]  This                   A pointer to the EDKII_USB_ETHERNET_PROTOCOL instance.
  @param[out] UsbUnionFunDescriptor  A pointer to the union functional descriptor.

  @retval EFI_UNSUPPORTED            CDC EEM defines no functional descriptors.

**/
EFI_STATUS
EFIAPI
GetUsbUnionFunDescriptor (
  IN  EDKII_USB_ETHERNET_PROTOCOL  *This,
  OUT USB_UNION_FUN_DESCRIPTOR     *UsbUnionFunDescriptor
  )
{
  return EFI_UNSUPPORTED;
}

/**
  Retrieve USB CDC Ethernet Networking Functional Descriptor (unsupported in CDC EEM).

  @param[in]  This                 A pointer to the EDKII_USB_ETHERNET_PROTOCOL instance.
  @param[out] UsbEthFunDescriptor  A pointer to the Ethernet functional descriptor.

  @retval EFI_UNSUPPORTED          CDC EEM defines no functional descriptors.

**/
EFI_STATUS
EFIAPI
GetUsbEthFunDescriptor (
  IN  EDKII_USB_ETHERNET_PROTOCOL  *This,
  OUT USB_ETHERNET_FUN_DESCRIPTOR  *UsbEthFunDescriptor
  )
{
  return EFI_UNSUPPORTED;
}

/**
  Configure USB Ethernet multicast filters (unsupported in CDC EEM).

  @param[in] This       A pointer to the EDKII_USB_ETHERNET_PROTOCOL instance.
  @param[in] Value      Number of multicast filters.
  @param[in] McastAddr  A pointer to the multicast address list.

  @retval EFI_UNSUPPORTED  CDC EEM does not support multicast filter requests.

**/
EFI_STATUS
EFIAPI
SetUsbEthMcastFilter (
  IN EDKII_USB_ETHERNET_PROTOCOL  *This,
  IN UINT16                       Value,
  IN VOID                         *McastAddr
  )
{
  return EFI_UNSUPPORTED;
}

/**
  Configure USB Ethernet power management pattern filter (unsupported in CDC EEM).

  @param[in] This           A pointer to the EDKII_USB_ETHERNET_PROTOCOL instance.
  @param[in] Value          Filter number.
  @param[in] Length         Size of the pattern filter data.
  @param[in] PatternFilter  A pointer to the pattern filter structure.

  @retval EFI_UNSUPPORTED   CDC EEM does not support power pattern filters.

**/
EFI_STATUS
EFIAPI
SetUsbEthPowerFilter (
  IN EDKII_USB_ETHERNET_PROTOCOL  *This,
  IN UINT16                       Value,
  IN UINT16                       Length,
  IN VOID                         *PatternFilter
  )
{
  return EFI_UNSUPPORTED;
}

/**
  Retrieve USB Ethernet power management pattern filter status (unsupported in CDC EEM).

  @param[in]  This           A pointer to the EDKII_USB_ETHERNET_PROTOCOL instance.
  @param[in]  Value          Filter number.
  @param[out] PatternActive  A pointer to the pattern active status.

  @retval EFI_UNSUPPORTED    CDC EEM does not support power pattern filters.

**/
EFI_STATUS
EFIAPI
GetUsbEthPowerFilter (
  IN  EDKII_USB_ETHERNET_PROTOCOL  *This,
  IN  UINT16                       Value,
  OUT BOOLEAN                      *PatternActive
  )
{
  return EFI_UNSUPPORTED;
}

/**
  Configure USB Ethernet packet filter settings (unsupported in CDC EEM).

  @param[in] This   A pointer to the EDKII_USB_ETHERNET_PROTOCOL instance.
  @param[in] Value  Packet filter bitmap.

  @retval EFI_UNSUPPORTED  CDC EEM does not support packet filter requests.

**/
EFI_STATUS
EFIAPI
SetUsbEthPacketFilter (
  IN EDKII_USB_ETHERNET_PROTOCOL  *This,
  IN UINT16                       Value
  )
{
  return EFI_UNSUPPORTED;
}

/**
  Retrieve USB Ethernet device statistics (unsupported in CDC EEM).

  @param[in]  This             A pointer to the EDKII_USB_ETHERNET_PROTOCOL instance.
  @param[in]  FeatureSelector  Feature selector identifying the statistic.
  @param[out] Statistic        A pointer to the statistic value buffer.

  @retval EFI_UNSUPPORTED      CDC EEM does not support statistic requests.

**/
EFI_STATUS
EFIAPI
GetUsbEthStatistic (
  IN  EDKII_USB_ETHERNET_PROTOCOL  *This,
  IN  UINT16                       FeatureSelector,
  OUT VOID                         *Statistic
  )
{
  return EFI_UNSUPPORTED;
}
