/** @file
  Acts as header for private functions under test in Dhcp6Io.c

  Copyright (c) Microsoft Corporation
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#pragma once

////////////////////////////////////////////////////////////////////////////////
// These are the functions that are being unit tested
////////////////////////////////////////////////////////////////////////////////

#include <Uefi.h>

/**
  Seeks the Inner Options from a DHCP6 Option

  @param[in]  IaType          The type of the IA option.
  @param[in]  Option          The pointer to the DHCP6 Option.
  @param[in]  OptionLen       The length of the DHCP6 Option.
  @param[out] IaInnerOpt      The pointer to the IA inner option.
  @param[out] IaInnerLen      The length of the IA inner option.

  @retval EFI_SUCCESS         Seek the inner option successfully.
  @retval EFI_DEVICE_ERROR    The OptionLen is invalid.
*/
EFI_STATUS
Dhcp6SeekInnerOptionSafe (
  UINT16  IaType,
  UINT8   *Option,
  UINT32  OptionLen,
  UINT8   **IaInnerOpt,
  UINT16  *IaInnerLen
  );

/**
  Seek StatusCode Option in package. A Status Code option may appear in the
  options field of a DHCP message and/or in the options field of another option.
  See details in section 22.13, RFC3315.

  @param[in]       Instance        The pointer to the Dhcp6 instance.
  @param[in]       Packet          The pointer to reply messages.
  @param[out]      Option          The pointer to status code option.

  @retval EFI_SUCCESS              Seek status code option successfully.
  @retval EFI_DEVICE_ERROR         An unexpected error.

**/
EFI_STATUS
Dhcp6SeekStsOption (
  IN     DHCP6_INSTANCE    *Instance,
  IN     EFI_DHCP6_PACKET  *Packet,
  OUT    UINT8             **Option
  );

/**
  Update Ia according to the new reply message.

  @param[in, out]  Instance        The pointer to the Dhcp6 instance.
  @param[in]       Packet          The pointer to reply messages.

  @retval EFI_SUCCESS         Updated the Ia information successfully.
  @retval EFI_DEVICE_ERROR    An unexpected error.

**/
EFI_STATUS
Dhcp6UpdateIaInfo (
  IN OUT DHCP6_INSTANCE    *Instance,
  IN     EFI_DHCP6_PACKET  *Packet
  );

/**
  Verify that a DHCPv6 option lies entirely within the packet that contains
  it, and return the option data length.

  @param[in]  Packet          The pointer to the packet that contains Option.
  @param[in]  Option          The pointer to the first octet of the option.
  @param[out] OptLen          The option data length in host byte order.

  @retval EFI_SUCCESS            The option is within the packet. OptLen is updated.
  @retval EFI_INVALID_PARAMETER  Packet, Option or OptLen is NULL.
  @retval EFI_DEVICE_ERROR       The packet length is inconsistent, or the
                                 option header or data is outside the packet.
**/
EFI_STATUS
Dhcp6GetValidatedOptionLen (
  IN  EFI_DHCP6_PACKET  *Packet,
  IN  UINT8             *Option,
  OUT UINT16            *OptLen
  );

/**
  Validate a Server Identifier option and return a pointer to its DUID.

  @param[in]  Packet          The pointer to the packet that contains Option.
  @param[in]  Option          The pointer to the first octet of the Server
                              Identifier option.
  @param[out] ServerId        The pointer to the DUID within Packet. The
                              Length field is in network byte order and may
                              be unaligned.

  @retval EFI_SUCCESS            The option is valid. ServerId is updated.
  @retval EFI_INVALID_PARAMETER  Packet, Option or ServerId is NULL.
  @retval EFI_DEVICE_ERROR       The option is outside the packet or the DUID
                                 length is outside the RFC 8415 bounds.
**/
EFI_STATUS
Dhcp6GetValidatedServerId (
  IN  EFI_DHCP6_PACKET  *Packet,
  IN  UINT8             *Option,
  OUT EFI_DHCP6_DUID    **ServerId
  );

/**
  Check that a packet has a Client Identifier option that holds the client's
  DUID (RFC 8415 Sections 16.3 and 16.10).

  @param[in]  Packet          The pointer to the packet to check.
  @param[in]  ClientId        The pointer to the client's DUID.

  @retval TRUE   The packet has a Client Identifier option that lies inside
                 the packet and holds exactly the client's DUID.
  @retval FALSE  Packet or ClientId is NULL, or the option is missing, lies
                 outside the packet, or does not hold the client's DUID.
**/
BOOLEAN
Dhcp6IsValidClientId (
  IN EFI_DHCP6_PACKET  *Packet,
  IN EFI_DHCP6_DUID    *ClientId
  );

/**
  Handle with the Dhcp6 advertisement message.

  @param[in]      Instance        The pointer to the Dhcp6 instance.
  @param[in, out] PacketPtr       On input, the pointer to the received Dhcp6
                                  advertisement message. On output, the pointer
                                  to the current packet, which the
                                  Dhcp6RcvdAdvertise or Dhcp6RcvdReply callback
                                  may have replaced. The caller owns this
                                  packet and must free it.

  @retval EFI_SUCCESS           Processed the advertisement message successfully.
  @retval EFI_NOT_READY         The advertisement message was cached, or the
                                selected advertisement message was invalid and
                                has been discarded.
  @retval EFI_OUT_OF_RESOURCES  Required system resources could not be allocated.
  @retval EFI_DEVICE_ERROR      An unexpected error.
  @retval Others                Failed to process the advertise message.

**/
EFI_STATUS
Dhcp6HandleAdvertiseMsg (
  IN     DHCP6_INSTANCE    *Instance,
  IN OUT EFI_DHCP6_PACKET  **PacketPtr
  );
