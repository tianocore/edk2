/** @file
  RPMI MM payloads carried by SBI MPXY.

  An MPXY channel identifies the RPMI service group, and MessageId identifies
  the service. Buffers contain payloads only, not a second RPMI message header.
  Request forwarding is an AMI local-domain extension in the vendor range;
  upstream Request-Forward group 0xD carries RPMI-framed messages instead.

  Copyright (c) 2026, American Megatrends International LLC.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#ifndef RISCV_RPMI_MM_H_
#define RISCV_RPMI_MM_H_

#include <Base.h>

#define RPMI_MPXY_PROTOCOL_ID              0
#define RPMI_MM_SERVICE_GROUP_ID           0x000B
#define RPMI_MM_REQFWD_SERVICE_GROUP_ID    0x8000
#define RPMI_SERVICE_GROUP_ATTRIBUTE       0x80000000U
#define RPMI_VERSION_MAJOR(Version)        ((Version) >> 16)

#define RPMI_MM_GET_ATTRIBUTES             2
#define RPMI_MM_COMMUNICATE                3
#define RPMI_MM_REQFWD_RETRIEVE             2
#define RPMI_MM_REQFWD_COMPLETE             3

#define RPMI_STATUS_SUCCESS                 0
#define RPMI_STATUS_FAILED                 (-1)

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
} RPMI_MM_REQFWD_RETRIEVE_REQUEST;

typedef struct {
  INT32                          Status;
  UINT32                         Remaining;
  UINT32                         Returned;
  RPMI_MM_COMMUNICATE_REQUEST    Request;
} RPMI_MM_REQFWD_RETRIEVE_RESPONSE;

typedef struct {
  INT32    Status;
} RPMI_MM_REQFWD_COMPLETE_RESPONSE;

STATIC_ASSERT (sizeof (RPMI_MM_GET_ATTRIBUTES_RESPONSE) == 20, "RPMI MM attributes payload size");
STATIC_ASSERT (sizeof (RPMI_MM_COMMUNICATE_REQUEST) == 16, "RPMI MM request payload size");
STATIC_ASSERT (sizeof (RPMI_MM_COMMUNICATE_RESPONSE) == 8, "RPMI MM response payload size");
STATIC_ASSERT (sizeof (RPMI_MM_REQFWD_RETRIEVE_REQUEST) == 4, "Local ReqFwd request payload size");
STATIC_ASSERT (sizeof (RPMI_MM_REQFWD_RETRIEVE_RESPONSE) == 28, "Local ReqFwd response payload size");
STATIC_ASSERT (sizeof (RPMI_MM_REQFWD_COMPLETE_RESPONSE) == 4, "Local ReqFwd acknowledgement payload size");

#endif
