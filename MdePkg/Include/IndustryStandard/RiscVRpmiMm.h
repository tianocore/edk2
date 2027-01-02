/** @file
  RPMI Management Mode and Request Forward services over SBI MPXY.

  MPXY identifies the outer service by channel and message ID. Only the
  forwarded request and its acknowledgement contain an RPMI message header.

  Copyright (c) 2026, American Megatrends International LLC.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Revision Reference:
  - RISC-V Platform Management Interface Specification (RPMI), v1.0
    - Chapter 2: Messaging Protocol
    - Chapter 3: Service Groups
      - MANAGEMENT_MODE (0x000B)
      - REQUEST_FORWARD (0x000D)
    - Chapter 4: Integration with SBI MPXY Extension
    https://docs.riscv.org/reference/rpmi/v1.0/index.html
  - RISC-V Supervisor Binary Interface Specification, v3.0
    - Message Proxy Extension (MPXY)
    https://docs.riscv.org/reference/sbi/v3.0/ext-mpxy.html

**/

#pragma once

#include <Base.h>

#define RPMI_MPXY_PROTOCOL_ID  0

//
// RPMI service group identifiers.
//
#define RPMI_MM_SERVICE_GROUP_ID      0x000B
#define RPMI_REQFWD_SERVICE_GROUP_ID  0x000D

//
// RPMI Management Mode services.
//
#define RPMI_MM_GET_ATTRIBUTES  0x02
#define RPMI_MM_COMMUNICATE     0x03

//
// RPMI Request Forward services.
//
#define RPMI_REQFWD_RETRIEVE_CURRENT_MESSAGE  0x02
#define RPMI_REQFWD_COMPLETE_CURRENT_MESSAGE  0x03

#define RPMI_SERVICE_GROUP_ATTRIBUTE  0x80000000U

/**
  Extract the major version from a 32-bit RPMI version value.

  @param  Version  Encoded RPMI version.

  @return The major version in bits 31:16.
**/
#define RPMI_VERSION_MAJOR(Version)  ((Version) >> 16)

#define RPMI_MM_VERSION_1_0  0x00010000U

#define RPMI_MESSAGE_NORMAL_REQUEST   0x00
#define RPMI_MESSAGE_ACKNOWLEDGEMENT  0x02
#define RPMI_MESSAGE_TRANSPORT_FLAG   BIT3

#define RPMI_STATUS_SUCCESS            0
#define RPMI_STATUS_FAILED             (-1)
#define RPMI_STATUS_NOT_SUPPORTED      (-2)
#define RPMI_STATUS_INVALID_PARAMETER  (-3)
#define RPMI_STATUS_DENIED             (-4)
#define RPMI_STATUS_INVALID_ADDRESS    (-5)
#define RPMI_STATUS_NO_DATA            (-14)

typedef struct {
  UINT16    ServiceGroupId;
  UINT8     ServiceId;
  UINT8     Flags;
  UINT16    DataLength;
  UINT16    Token;
} RPMI_MESSAGE_HEADER;

typedef struct {
  UINT32    IpDataOffset;
  UINT32    IpDataSize;
  UINT32    OpDataOffset;
  UINT32    OpDataSize;
} RPMI_MM_COMMUNICATE_REQUEST;

typedef struct {
  INT32     Status;
  UINT32    RetDataSize;
} RPMI_MM_COMMUNICATE_RESPONSE;

typedef struct {
  INT32     Status;
  UINT32    MmVersion;
  UINT32    ShmemAddrLow;
  UINT32    ShmemAddrHigh;
  UINT32    ShmemSize;
} RPMI_MM_GET_ATTRIBUTES_RESPONSE;

typedef struct {
  UINT32    StartIndex;
} RPMI_REQFWD_RETRIEVE_REQUEST;

///
/// GET_ATTRIBUTES ends after Header. COMMUNICATE also carries Request.
///
typedef struct {
  INT32                          Status;
  UINT32                         Remaining;
  UINT32                         Returned;
  RPMI_MESSAGE_HEADER            Header;
  RPMI_MM_COMMUNICATE_REQUEST    Request;
} RPMI_MM_REQFWD_RETRIEVE_RESPONSE;

typedef union {
  INT32                              Status;
  RPMI_MM_GET_ATTRIBUTES_RESPONSE    Attributes;
  RPMI_MM_COMMUNICATE_RESPONSE       Communicate;
} RPMI_MM_REQFWD_COMPLETE_DATA;

typedef struct {
  RPMI_MESSAGE_HEADER             Header;
  RPMI_MM_REQFWD_COMPLETE_DATA    Data;
} RPMI_MM_REQFWD_COMPLETE_REQUEST;

typedef struct {
  INT32     Status;
  UINT32    NumMessages;
} RPMI_REQFWD_COMPLETE_RESPONSE;

STATIC_ASSERT (sizeof (RPMI_MESSAGE_HEADER) == 8, "RPMI message header size");
STATIC_ASSERT (sizeof (RPMI_MM_GET_ATTRIBUTES_RESPONSE) == 20, "RPMI MM attributes payload size");
STATIC_ASSERT (sizeof (RPMI_MM_COMMUNICATE_REQUEST) == 16, "RPMI MM request payload size");
STATIC_ASSERT (sizeof (RPMI_MM_COMMUNICATE_RESPONSE) == 8, "RPMI MM response payload size");
STATIC_ASSERT (sizeof (RPMI_REQFWD_RETRIEVE_REQUEST) == 4, "RPMI retrieve request size");
STATIC_ASSERT (sizeof (RPMI_MM_REQFWD_RETRIEVE_RESPONSE) == 36, "RPMI MM maximum retrieve response size");
STATIC_ASSERT (sizeof (RPMI_MM_REQFWD_COMPLETE_REQUEST) == 28, "RPMI MM maximum completion size");
STATIC_ASSERT (sizeof (RPMI_REQFWD_COMPLETE_RESPONSE) == 8, "RPMI completion response size");
