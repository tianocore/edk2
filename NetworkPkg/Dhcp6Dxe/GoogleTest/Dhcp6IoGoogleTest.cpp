/** @file
  Tests for Dhcp6Io.c.

  Copyright (c) Microsoft Corporation
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/
#include <Library/GoogleTestLib.h>

extern "C" {
  #include <Uefi.h>
  #include <Library/BaseLib.h>
  #include <Library/DebugLib.h>
  #include <Library/BaseMemoryLib.h>
  #include "../Dhcp6Impl.h"
  #include "../Dhcp6Utility.h"
  #include "Dhcp6IoGoogleTest.h"
}

#include <stdlib.h>
#include <string.h>

////////////////////////////////////////////////////////////////////////
// Defines
////////////////////////////////////////////////////////////////////////

#define DHCP6_PACKET_MAX_LEN  1500

// This definition is used by this test but is also required to compile
// by Dhcp6Io.c
#define DHCPV6_OPTION_IA_NA  3
#define DHCPV6_OPTION_IA_TA  4

#define SEARCH_PATTERN      0xDEADC0DE
#define SEARCH_PATTERN_LEN  sizeof(SEARCH_PATTERN)

////////////////////////////////////////////////////////////////////////
// Test structures for IA_NA and IA_TA options
////////////////////////////////////////////////////////////////////////
typedef struct {
  UINT16    Code;
  UINT16    Len;
  UINT32    IAID;
} DHCPv6_OPTION;

typedef struct {
  DHCPv6_OPTION    Header;
  UINT32           T1;
  UINT32           T2;
  UINT8            InnerOptions[0];
} DHCPv6_OPTION_IA_NA;

typedef struct {
  DHCPv6_OPTION    Header;
  UINT8            InnerOptions[0];
} DHCPv6_OPTION_IA_TA;

////////////////////////////////////////////////////////////////////////
// Symbol Definitions
// These functions are not directly under test - but required to compile
////////////////////////////////////////////////////////////////////////

// mAllDhcpRelayAndServersAddress, required by Dhcp6Io.c, is defined by
// Dhcp6Impl.c, which is built into this test for EfiDhcp6Parse ().

//
// Status returned by the UdpIoSendDatagram () stub. A test that changes it
// must restore EFI_SUCCESS.
//
static EFI_STATUS  mUdpIoSendStatus = EFI_SUCCESS;

EFI_STATUS
EFIAPI
UdpIoSendDatagram (
  IN  UDP_IO           *UdpIo,
  IN  NET_BUF          *Packet,
  IN  UDP_END_POINT    *EndPoint OPTIONAL,
  IN  EFI_IP_ADDRESS   *Gateway  OPTIONAL,
  IN  UDP_IO_CALLBACK  CallBack,
  IN  VOID             *Context
  )
{
  //
  // A failed transmit is not queued, so the callback is not invoked.
  //
  if (EFI_ERROR (mUdpIoSendStatus)) {
    return mUdpIoSendStatus;
  }

  //
  // Complete the transmit at once, as UdpIo does, so the caller frees Packet.
  //
  if (CallBack != NULL) {
    CallBack (Packet, EndPoint, EFI_SUCCESS, Context);
  }

  return EFI_SUCCESS;
}

EFI_STATUS
EFIAPI
UdpIoRecvDatagram (
  IN  UDP_IO           *UdpIo,
  IN  UDP_IO_CALLBACK  CallBack,
  IN  VOID             *Context,
  IN  UINT32           HeadLen
  )
{
  return EFI_SUCCESS;
}

////////////////////////////////////////////////////////////////////////
// Dhcp6AppendOptionTest Tests
////////////////////////////////////////////////////////////////////////

class Dhcp6AppendOptionTest : public ::testing::Test {
public:
  UINT8 *Buffer = NULL;
  EFI_DHCP6_PACKET *Packet;

protected:
  // Add any setup code if needed
  virtual void
  SetUp (
    )
  {
    // Initialize any resources or variables
    Buffer = (UINT8 *)AllocateZeroPool (DHCP6_PACKET_MAX_LEN);
    ASSERT_NE (Buffer, (UINT8 *)NULL);

    Packet       = (EFI_DHCP6_PACKET *)Buffer;
    Packet->Size = DHCP6_PACKET_MAX_LEN;
  }

  // Add any cleanup code if needed
  virtual void
  TearDown (
    )
  {
    // Clean up any resources or variables
    if (Buffer != NULL) {
      FreePool (Buffer);
    }
  }
};

// Test Description:
// Attempt to append an option to a packet that is too small by a duid that is too large
TEST_F (Dhcp6AppendOptionTest, InvalidDataExpectBufferTooSmall) {
  UINT8           *Cursor;
  EFI_DHCP6_DUID  *UntrustedDuid;
  EFI_STATUS      Status;

  UntrustedDuid = (EFI_DHCP6_DUID *)AllocateZeroPool (sizeof (EFI_DHCP6_DUID));
  ASSERT_NE (UntrustedDuid, (EFI_DHCP6_DUID *)NULL);

  UntrustedDuid->Length = NTOHS (0xFFFF);

  Cursor = Dhcp6AppendOptionTest::Packet->Dhcp6.Option;

  Status = Dhcp6AppendOption (
             Dhcp6AppendOptionTest::Packet,
             &Cursor,
             HTONS (Dhcp6OptServerId),
             UntrustedDuid->Length,
             UntrustedDuid->Duid
             );

  ASSERT_EQ (Status, EFI_BUFFER_TOO_SMALL);
}

// Test Description:
// Attempt to append an option to a packet that is large enough
TEST_F (Dhcp6AppendOptionTest, ValidDataExpectSuccess) {
  UINT8           *Cursor;
  EFI_DHCP6_DUID  *UntrustedDuid;
  EFI_STATUS      Status;
  UINTN           OriginalLength;

  UINT8  Duid[6] = { 0x00, 0x01, 0x02, 0x03, 0x04, 0x05 };

  Packet->Length = sizeof (EFI_DHCP6_HEADER);
  OriginalLength = Packet->Length;

  UntrustedDuid = (EFI_DHCP6_DUID *)AllocateZeroPool (OFFSET_OF (EFI_DHCP6_DUID, Duid) + sizeof (Duid));
  ASSERT_NE (UntrustedDuid, (EFI_DHCP6_DUID *)NULL);

  UntrustedDuid->Length = NTOHS (sizeof (Duid));
  CopyMem (UntrustedDuid->Duid, Duid, sizeof (Duid));

  Cursor = Dhcp6AppendOptionTest::Packet->Dhcp6.Option;

  Status = Dhcp6AppendOption (
             Dhcp6AppendOptionTest::Packet,
             &Cursor,
             HTONS (Dhcp6OptServerId),
             UntrustedDuid->Length,
             UntrustedDuid->Duid
             );

  ASSERT_EQ (Status, EFI_SUCCESS);

  // verify that the pointer to cursor moved by the expected amount
  ASSERT_EQ (Cursor, (UINT8 *)Dhcp6AppendOptionTest::Packet->Dhcp6.Option + sizeof (Duid) + 4);

  // verify that the length of the packet is now the expected amount
  ASSERT_EQ (Dhcp6AppendOptionTest::Packet->Length, OriginalLength + sizeof (Duid) + 4);
}

////////////////////////////////////////////////////////////////////////
// Dhcp6AppendETOption Tests
////////////////////////////////////////////////////////////////////////

class Dhcp6AppendETOptionTest : public ::testing::Test {
public:
  UINT8 *Buffer = NULL;
  EFI_DHCP6_PACKET *Packet;

protected:
  // Add any setup code if needed
  virtual void
  SetUp (
    )
  {
    // Initialize any resources or variables
    Buffer = (UINT8 *)AllocateZeroPool (DHCP6_PACKET_MAX_LEN);
    ASSERT_NE (Buffer, (UINT8 *)NULL);

    Packet         = (EFI_DHCP6_PACKET *)Buffer;
    Packet->Size   = DHCP6_PACKET_MAX_LEN;
    Packet->Length = sizeof (EFI_DHCP6_HEADER);
  }

  // Add any cleanup code if needed
  virtual void
  TearDown (
    )
  {
    // Clean up any resources or variables
    if (Buffer != NULL) {
      FreePool (Buffer);
    }
  }
};

// Test Description:
// Attempt to append an option to a packet that is too small by a duid that is too large
TEST_F (Dhcp6AppendETOptionTest, InvalidDataExpectBufferTooSmall) {
  UINT8           *Cursor;
  EFI_STATUS      Status;
  DHCP6_INSTANCE  Instance;
  UINT16          ElapsedTimeVal;
  UINT16          *ElapsedTime;

  Cursor      = Dhcp6AppendETOptionTest::Packet->Dhcp6.Option;
  ElapsedTime = &ElapsedTimeVal;

  Packet->Length = Packet->Size - 2;

  Status = Dhcp6AppendETOption (
             Dhcp6AppendETOptionTest::Packet,
             &Cursor,
             &Instance,                    // Instance is not used in this function
             &ElapsedTime
             );

  // verify that we error out because the packet is too small for the option header
  ASSERT_EQ (Status, EFI_BUFFER_TOO_SMALL);

  // reset the length
  Packet->Length = sizeof (EFI_DHCP6_HEADER);
}

// Test Description:
// Attempt to append an option to a packet that is large enough
TEST_F (Dhcp6AppendETOptionTest, ValidDataExpectSuccess) {
  UINT8           *Cursor;
  EFI_STATUS      Status;
  DHCP6_INSTANCE  Instance;
  UINT16          ElapsedTimeVal;
  UINT16          *ElapsedTime;
  UINTN           ExpectedSize;
  UINTN           OriginalLength;

  Cursor         = Dhcp6AppendETOptionTest::Packet->Dhcp6.Option;
  ElapsedTime    = &ElapsedTimeVal;
  ExpectedSize   = 6;
  OriginalLength = Packet->Length;

  Status = Dhcp6AppendETOption (
             Dhcp6AppendETOptionTest::Packet,
             &Cursor,
             &Instance,                    // Instance is not used in this function
             &ElapsedTime
             );

  // verify that the status is EFI_SUCCESS
  ASSERT_EQ (Status, EFI_SUCCESS);

  // verify that the pointer to cursor moved by the expected amount
  ASSERT_EQ (Cursor, (UINT8 *)Dhcp6AppendETOptionTest::Packet->Dhcp6.Option + ExpectedSize);

  // verify that the length of the packet is now the expected amount
  ASSERT_EQ (Dhcp6AppendETOptionTest::Packet->Length, OriginalLength + ExpectedSize);
}

////////////////////////////////////////////////////////////////////////
// Dhcp6AppendIaOption Tests
////////////////////////////////////////////////////////////////////////

class Dhcp6AppendIaOptionTest : public ::testing::Test {
public:
  UINT8 *Buffer = NULL;
  EFI_DHCP6_PACKET *Packet;
  EFI_DHCP6_IA *Ia;

protected:
  // Add any setup code if needed
  virtual void
  SetUp (
    )
  {
    // Initialize any resources or variables
    Buffer = (UINT8 *)AllocateZeroPool (DHCP6_PACKET_MAX_LEN);
    ASSERT_NE (Buffer, (UINT8 *)NULL);

    Packet       = (EFI_DHCP6_PACKET *)Buffer;
    Packet->Size = DHCP6_PACKET_MAX_LEN;

    Ia = (EFI_DHCP6_IA *)AllocateZeroPool (sizeof (EFI_DHCP6_IA) + sizeof (EFI_DHCP6_IA_ADDRESS) * 2);
    ASSERT_NE (Ia, (EFI_DHCP6_IA *)NULL);

    CopyMem (Ia->IaAddress, mAllDhcpRelayAndServersAddress.Addr, sizeof (EFI_IPv6_ADDRESS));
    CopyMem (Ia->IaAddress + 1, mAllDhcpRelayAndServersAddress.Addr, sizeof (EFI_IPv6_ADDRESS));

    Ia->IaAddressCount = 2;
  }

  // Add any cleanup code if needed
  virtual void
  TearDown (
    )
  {
    // Clean up any resources or variables
    if (Buffer != NULL) {
      FreePool (Buffer);
    }

    if (Ia != NULL) {
      FreePool (Ia);
    }
  }
};

// Test Description:
// Attempt to append an option to a packet that doesn't have enough space
// for the option header
TEST_F (Dhcp6AppendIaOptionTest, IaNaInvalidDataExpectBufferTooSmall) {
  UINT8       *Cursor;
  EFI_STATUS  Status;

  Packet->Length = Packet->Size - 2;

  Ia->Descriptor.Type = Dhcp6OptIana;
  Ia->Descriptor.IaId = 0x12345678;

  Cursor = Dhcp6AppendIaOptionTest::Packet->Dhcp6.Option;

  Status = Dhcp6AppendIaOption (
             Dhcp6AppendIaOptionTest::Packet,
             &Cursor,
             Ia,
             0x12345678,
             0x11111111,
             Dhcp6OptIana
             );

  // verify that we error out because the packet is too small for the option header
  ASSERT_EQ (Status, EFI_BUFFER_TOO_SMALL);

  // reset the length
  Packet->Length = sizeof (EFI_DHCP6_HEADER);
}

// Test Description:
// Attempt to append an option to a packet that doesn't have enough space
// for the option header
TEST_F (Dhcp6AppendIaOptionTest, IaTaInvalidDataExpectBufferTooSmall) {
  UINT8       *Cursor;
  EFI_STATUS  Status;

  // Use up nearly all the space in the packet
  Packet->Length = Packet->Size - 2;

  Ia->Descriptor.Type = Dhcp6OptIata;
  Ia->Descriptor.IaId = 0x12345678;

  Cursor = Dhcp6AppendIaOptionTest::Packet->Dhcp6.Option;

  Status = Dhcp6AppendIaOption (
             Dhcp6AppendIaOptionTest::Packet,
             &Cursor,
             Ia,
             0,
             0,
             Dhcp6OptIata
             );

  // verify that we error out because the packet is too small for the option header
  ASSERT_EQ (Status, EFI_BUFFER_TOO_SMALL);

  // reset the length
  Packet->Length = sizeof (EFI_DHCP6_HEADER);
}

TEST_F (Dhcp6AppendIaOptionTest, IaNaValidDataExpectSuccess) {
  UINT8       *Cursor;
  EFI_STATUS  Status;
  UINTN       ExpectedSize;
  UINTN       OriginalLength;

  //
  // 2 bytes for the option header type
  //
  ExpectedSize = 2;
  //
  // 2 bytes for the option header length
  //
  ExpectedSize += 2;
  //
  // 4 bytes for the IAID
  //
  ExpectedSize += 4;
  //
  // + 4 bytes for the T1
  //
  ExpectedSize += 4;
  //
  // + 4 bytes for the T2
  //
  ExpectedSize += 4;
  //
  // + (4 + sizeof (EFI_DHCP6_IA_ADDRESS)) * 2;
  //   + 2 bytes for the option header type
  //   + 2 bytes for the option header length
  //   + sizeof (EFI_DHCP6_IA_ADDRESS) for the IA Address
  //
  ExpectedSize += (4 + sizeof (EFI_DHCP6_IA_ADDRESS)) * 2;

  Cursor = Dhcp6AppendIaOptionTest::Packet->Dhcp6.Option;

  Packet->Length = sizeof (EFI_DHCP6_HEADER);
  OriginalLength = Packet->Length;

  Ia->Descriptor.Type = Dhcp6OptIana;
  Ia->Descriptor.IaId = 0x12345678;

  Status = Dhcp6AppendIaOption (
             Dhcp6AppendIaOptionTest::Packet,
             &Cursor,
             Ia,
             0x12345678,
             0x12345678,
             Dhcp6OptIana
             );

  // verify that the pointer to cursor moved by the expected amount
  ASSERT_EQ (Cursor, (UINT8 *)Dhcp6AppendIaOptionTest::Packet->Dhcp6.Option + ExpectedSize);

  // verify that the length of the packet is now the expected amount
  ASSERT_EQ (Dhcp6AppendIaOptionTest::Packet->Length, OriginalLength + ExpectedSize);

  // verify that the status is EFI_SUCCESS
  ASSERT_EQ (Status, EFI_SUCCESS);
}

TEST_F (Dhcp6AppendIaOptionTest, IaTaValidDataExpectSuccess) {
  UINT8       *Cursor;
  EFI_STATUS  Status;
  UINTN       ExpectedSize;
  UINTN       OriginalLength;

  //
  // 2 bytes for the option header type
  //
  ExpectedSize = 2;
  //
  // 2 bytes for the option header length
  //
  ExpectedSize += 2;
  //
  // 4 bytes for the IAID
  //
  ExpectedSize += 4;
  //
  // + (4 + sizeof (EFI_DHCP6_IA_ADDRESS)) * 2;
  //   + 2 bytes for the option header type
  //   + 2 bytes for the option header length
  //   + sizeof (EFI_DHCP6_IA_ADDRESS) for the IA Address
  //
  ExpectedSize += (4 + sizeof (EFI_DHCP6_IA_ADDRESS)) * 2;

  Cursor = Dhcp6AppendIaOptionTest::Packet->Dhcp6.Option;

  Packet->Length = sizeof (EFI_DHCP6_HEADER);
  OriginalLength = Packet->Length;

  Ia->Descriptor.Type = Dhcp6OptIata;
  Ia->Descriptor.IaId = 0x12345678;

  Status = Dhcp6AppendIaOption (
             Dhcp6AppendIaOptionTest::Packet,
             &Cursor,
             Ia,
             0,
             0,
             Dhcp6OptIata
             );

  // verify that the pointer to cursor moved by the expected amount
  ASSERT_EQ (Cursor, (UINT8 *)Dhcp6AppendIaOptionTest::Packet->Dhcp6.Option + ExpectedSize);

  // verify that the length of the packet is now the expected amount
  ASSERT_EQ (Dhcp6AppendIaOptionTest::Packet->Length, OriginalLength + ExpectedSize);

  // verify that the status is EFI_SUCCESS
  ASSERT_EQ (Status, EFI_SUCCESS);
}

////////////////////////////////////////////////////////////////////////
// Dhcp6SeekInnerOptionSafe Tests
////////////////////////////////////////////////////////////////////////

// Define a fixture for your tests if needed
class Dhcp6SeekInnerOptionSafeTest : public ::testing::Test {
protected:
  // Add any setup code if needed
  virtual void
  SetUp (
    )
  {
    // Initialize any resources or variables
  }

  // Add any cleanup code if needed
  virtual void
  TearDown (
    )
  {
    // Clean up any resources or variables
  }
};

// Test Description:
// This test verifies that Dhcp6SeekInnerOptionSafe returns EFI_SUCCESS when the IANA option is found.
TEST_F (Dhcp6SeekInnerOptionSafeTest, IANAValidOptionExpectSuccess) {
  EFI_STATUS           Result;
  UINT8                Option[sizeof (DHCPv6_OPTION_IA_NA) + SEARCH_PATTERN_LEN] = { 0 };
  UINT32               OptionLength                                              = sizeof (Option);
  DHCPv6_OPTION_IA_NA  *OptionPtr                                                = (DHCPv6_OPTION_IA_NA *)Option;
  UINT32               SearchPattern                                             = SEARCH_PATTERN;

  UINTN   SearchPatternLength = SEARCH_PATTERN_LEN;
  UINT8   *InnerOptionPtr     = NULL;
  UINT16  InnerOptionLength   = 0;

  OptionPtr->Header.Code = Dhcp6OptIana;
  OptionPtr->Header.Len  = HTONS (4 + 12); // Valid length has to be more than 12
  OptionPtr->Header.IAID = 0x12345678;
  OptionPtr->T1          = 0x11111111;
  OptionPtr->T2          = 0x22222222;
  CopyMem (OptionPtr->InnerOptions, &SearchPattern, SearchPatternLength);

  Result = Dhcp6SeekInnerOptionSafe (
             Dhcp6OptIana,
             Option,
             OptionLength,
             &InnerOptionPtr,
             &InnerOptionLength
             );
  ASSERT_EQ (Result, EFI_SUCCESS);
  ASSERT_EQ (InnerOptionLength, 4);
  ASSERT_EQ (CompareMem (InnerOptionPtr, &SearchPattern, SearchPatternLength), 0);
}

// Test Description:
// This test verifies that Dhcp6SeekInnerOptionSafe returns EFI_DEIVCE_ERROR when the IANA option size is invalid.
TEST_F (Dhcp6SeekInnerOptionSafeTest, IANAInvalidSizeExpectFail) {
  // Lets add an inner option of bytes we expect to find
  EFI_STATUS           Status;
  UINT8                Option[sizeof (DHCPv6_OPTION_IA_NA) + SEARCH_PATTERN_LEN] = { 0 };
  UINT32               OptionLength                                              = sizeof (Option);
  DHCPv6_OPTION_IA_NA  *OptionPtr                                                = (DHCPv6_OPTION_IA_NA *)Option;
  UINT32               SearchPattern                                             = SEARCH_PATTERN;

  UINTN   SearchPatternLength = SEARCH_PATTERN_LEN;
  UINT8   *InnerOptionPtr     = NULL;
  UINT16  InnerOptionLength   = 0;

  OptionPtr->Header.Code = Dhcp6OptIana;
  OptionPtr->Header.Len  = HTONS (4); // Set the length to lower than expected (12)
  OptionPtr->Header.IAID = 0x12345678;
  OptionPtr->T1          = 0x11111111;
  OptionPtr->T2          = 0x22222222;
  CopyMem (OptionPtr->InnerOptions, &SearchPattern, SearchPatternLength);

  // Set the InnerOptionLength to be less than the size of the option
  Status = Dhcp6SeekInnerOptionSafe (
             Dhcp6OptIana,
             Option,
             OptionLength,
             &InnerOptionPtr,
             &InnerOptionLength
             );
  ASSERT_EQ (Status, EFI_DEVICE_ERROR);

  // Now set the OptionLength to be less than the size of the option
  OptionLength = sizeof (DHCPv6_OPTION_IA_NA) - 1;
  Status       = Dhcp6SeekInnerOptionSafe (
                   Dhcp6OptIana,
                   Option,
                   OptionLength,
                   &InnerOptionPtr,
                   &InnerOptionLength
                   );
  ASSERT_EQ (Status, EFI_DEVICE_ERROR);
}

// Test Description:
// This test verifies that Dhcp6SeekInnerOptionSafe returns EFI_SUCCESS when the IATA option is found
TEST_F (Dhcp6SeekInnerOptionSafeTest, IATAValidOptionExpectSuccess) {
  // Lets add an inner option of bytes we expect to find
  EFI_STATUS           Status;
  UINT8                Option[sizeof (DHCPv6_OPTION_IA_TA) + SEARCH_PATTERN_LEN] = { 0 };
  UINT32               OptionLength                                              = sizeof (Option);
  DHCPv6_OPTION_IA_TA  *OptionPtr                                                = (DHCPv6_OPTION_IA_TA *)Option;
  UINT32               SearchPattern                                             = SEARCH_PATTERN;

  UINTN   SearchPatternLength = SEARCH_PATTERN_LEN;
  UINT8   *InnerOptionPtr     = NULL;
  UINT16  InnerOptionLength   = 0;

  OptionPtr->Header.Code = Dhcp6OptIata;
  OptionPtr->Header.Len  = HTONS (4 + 4); // Valid length has to be more than 4
  OptionPtr->Header.IAID = 0x12345678;
  CopyMem (OptionPtr->InnerOptions, &SearchPattern, SearchPatternLength);

  Status = Dhcp6SeekInnerOptionSafe (
             Dhcp6OptIata,
             Option,
             OptionLength,
             &InnerOptionPtr,
             &InnerOptionLength
             );
  ASSERT_EQ (Status, EFI_SUCCESS);
  ASSERT_EQ (InnerOptionLength, 4);
  ASSERT_EQ (CompareMem (InnerOptionPtr, &SearchPattern, SearchPatternLength), 0);
}

// Test Description:
// This test verifies that Dhcp6SeekInnerOptionSafe returns EFI_SUCCESS when the IATA option size is invalid.
TEST_F (Dhcp6SeekInnerOptionSafeTest, IATAInvalidSizeExpectFail) {
  // Lets add an inner option of bytes we expect to find
  EFI_STATUS           Status;
  UINT8                Option[sizeof (DHCPv6_OPTION_IA_TA) + SEARCH_PATTERN_LEN] = { 0 };
  UINT32               OptionLength                                              = sizeof (Option);
  DHCPv6_OPTION_IA_TA  *OptionPtr                                                = (DHCPv6_OPTION_IA_TA *)Option;
  UINT32               SearchPattern                                             = SEARCH_PATTERN;

  UINTN   SearchPatternLength = SEARCH_PATTERN_LEN;
  UINT8   *InnerOptionPtr     = NULL;
  UINT16  InnerOptionLength   = 0;

  OptionPtr->Header.Code = Dhcp6OptIata;
  OptionPtr->Header.Len  = HTONS (2); // Set the length to lower than expected (4)
  OptionPtr->Header.IAID = 0x12345678;
  CopyMem (OptionPtr->InnerOptions, &SearchPattern, SearchPatternLength);

  Status = Dhcp6SeekInnerOptionSafe (
             Dhcp6OptIata,
             Option,
             OptionLength,
             &InnerOptionPtr,
             &InnerOptionLength
             );
  ASSERT_EQ (Status, EFI_DEVICE_ERROR);

  // Now lets try modifying the OptionLength to be less than the size of the option
  OptionLength = sizeof (DHCPv6_OPTION_IA_TA) - 1;
  Status       = Dhcp6SeekInnerOptionSafe (
                   Dhcp6OptIata,
                   Option,
                   OptionLength,
                   &InnerOptionPtr,
                   &InnerOptionLength
                   );
  ASSERT_EQ (Status, EFI_DEVICE_ERROR);
}

// Test Description:
// This test verifies that any other Option Type fails
TEST_F (Dhcp6SeekInnerOptionSafeTest, InvalidOption) {
  // Lets add an inner option of bytes we expect to find
  EFI_STATUS           Result;
  UINT8                Option[sizeof (DHCPv6_OPTION_IA_TA) + SEARCH_PATTERN_LEN] = { 0 };
  UINT32               OptionLength                                              = sizeof (Option);
  DHCPv6_OPTION_IA_TA  *OptionPtr                                                = (DHCPv6_OPTION_IA_TA *)Option;
  UINT32               SearchPattern                                             = SEARCH_PATTERN;

  UINTN   SearchPatternLength = SEARCH_PATTERN_LEN;
  UINT8   *InnerOptionPtr     = NULL;
  UINT16  InnerOptionLength   = 0;

  OptionPtr->Header.Code = 0xC0DE;
  OptionPtr->Header.Len  = HTONS (2); // Set the length to lower than expected (4)
  OptionPtr->Header.IAID = 0x12345678;
  CopyMem (OptionPtr->InnerOptions, &SearchPattern, SearchPatternLength);

  Result = Dhcp6SeekInnerOptionSafe (0xC0DE, Option, OptionLength, &InnerOptionPtr, &InnerOptionLength);
  ASSERT_EQ (Result, EFI_DEVICE_ERROR);
}

// Test Description:
// This test verifies that Dhcp6SeekInnerOptionSafe rejects an IANA option whose
// declared length runs past the end of the option buffer.
TEST_F (Dhcp6SeekInnerOptionSafeTest, IANAInnerLenExceedsBufferExpectFail) {
  EFI_STATUS           Status;
  UINT8                Option[sizeof (DHCPv6_OPTION_IA_NA) + SEARCH_PATTERN_LEN] = { 0 };
  UINT32               OptionLength                                              = sizeof (Option);
  DHCPv6_OPTION_IA_NA  *OptionPtr                                                = (DHCPv6_OPTION_IA_NA *)Option;

  UINT8   *InnerOptionPtr   = NULL;
  UINT16  InnerOptionLength = 0;

  OptionPtr->Header.Code = Dhcp6OptIana;
  OptionPtr->Header.Len  = HTONS (0xFFFF); // Declare far more inner data than the buffer holds
  OptionPtr->Header.IAID = 0x12345678;
  OptionPtr->T1          = 0x11111111;
  OptionPtr->T2          = 0x22222222;

  Status = Dhcp6SeekInnerOptionSafe (
             Dhcp6OptIana,
             Option,
             OptionLength,
             &InnerOptionPtr,
             &InnerOptionLength
             );
  ASSERT_EQ (Status, EFI_DEVICE_ERROR);
}

// Test Description:
// This test verifies that Dhcp6SeekInnerOptionSafe rejects an IATA option whose
// declared length runs past the end of the option buffer.
TEST_F (Dhcp6SeekInnerOptionSafeTest, IATAInnerLenExceedsBufferExpectFail) {
  EFI_STATUS           Status;
  UINT8                Option[sizeof (DHCPv6_OPTION_IA_TA) + SEARCH_PATTERN_LEN] = { 0 };
  UINT32               OptionLength                                              = sizeof (Option);
  DHCPv6_OPTION_IA_TA  *OptionPtr                                                = (DHCPv6_OPTION_IA_TA *)Option;

  UINT8   *InnerOptionPtr   = NULL;
  UINT16  InnerOptionLength = 0;

  OptionPtr->Header.Code = Dhcp6OptIata;
  OptionPtr->Header.Len  = HTONS (0xFFFF); // Declare far more inner data than the buffer holds
  OptionPtr->Header.IAID = 0x12345678;

  Status = Dhcp6SeekInnerOptionSafe (
             Dhcp6OptIata,
             Option,
             OptionLength,
             &InnerOptionPtr,
             &InnerOptionLength
             );
  ASSERT_EQ (Status, EFI_DEVICE_ERROR);
}

// Test Description:
// This test verifies that Dhcp6SeekInnerOptionSafe rejects an IANA option whose
// declared inner length is one byte past the end of the option buffer.
TEST_F (Dhcp6SeekInnerOptionSafeTest, IANAInnerLenOffByOneExpectFail) {
  EFI_STATUS           Status;
  UINT8                Option[sizeof (DHCPv6_OPTION_IA_NA) + SEARCH_PATTERN_LEN] = { 0 };
  UINT32               OptionLength                                              = sizeof (Option);
  DHCPv6_OPTION_IA_NA  *OptionPtr                                                = (DHCPv6_OPTION_IA_NA *)Option;

  UINT8   *InnerOptionPtr   = NULL;
  UINT16  InnerOptionLength = 0;

  OptionPtr->Header.Code = Dhcp6OptIana;
  // One byte more inner data than OptionLen - DHCP6_MIN_SIZE_OF_IA_NA allows
  OptionPtr->Header.Len  = HTONS (DHCP6_SIZE_OF_COMBINED_IAID_T1_T2 + (OptionLength - DHCP6_MIN_SIZE_OF_IA_NA) + 1);
  OptionPtr->Header.IAID = 0x12345678;
  OptionPtr->T1          = 0x11111111;
  OptionPtr->T2          = 0x22222222;

  Status = Dhcp6SeekInnerOptionSafe (
             Dhcp6OptIana,
             Option,
             OptionLength,
             &InnerOptionPtr,
             &InnerOptionLength
             );
  ASSERT_EQ (Status, EFI_DEVICE_ERROR);
}

// Test Description:
// This test verifies that Dhcp6SeekInnerOptionSafe rejects an IATA option whose
// declared inner length is one byte past the end of the option buffer.
TEST_F (Dhcp6SeekInnerOptionSafeTest, IATAInnerLenOffByOneExpectFail) {
  EFI_STATUS           Status;
  UINT8                Option[sizeof (DHCPv6_OPTION_IA_TA) + SEARCH_PATTERN_LEN] = { 0 };
  UINT32               OptionLength                                              = sizeof (Option);
  DHCPv6_OPTION_IA_TA  *OptionPtr                                                = (DHCPv6_OPTION_IA_TA *)Option;

  UINT8   *InnerOptionPtr   = NULL;
  UINT16  InnerOptionLength = 0;

  OptionPtr->Header.Code = Dhcp6OptIata;
  // One byte more inner data than OptionLen - DHCP6_MIN_SIZE_OF_IA_TA allows
  OptionPtr->Header.Len  = HTONS ((UINT16)(DHCP6_SIZE_OF_IAID + (OptionLength - DHCP6_MIN_SIZE_OF_IA_TA) + 1));
  OptionPtr->Header.IAID = 0x12345678;

  Status = Dhcp6SeekInnerOptionSafe (
             Dhcp6OptIata,
             Option,
             OptionLength,
             &InnerOptionPtr,
             &InnerOptionLength
             );
  ASSERT_EQ (Status, EFI_DEVICE_ERROR);
}

// Test Description:
// This test verifies that Dhcp6SeekInnerOptionSafe accepts an IANA option whose
// declared inner length exactly matches OptionLen - DHCP6_MIN_SIZE_OF_IA_NA.
TEST_F (Dhcp6SeekInnerOptionSafeTest, IANAInnerLenExactMatchExpectSuccess) {
  EFI_STATUS           Status;
  UINT8                Option[sizeof (DHCPv6_OPTION_IA_NA) + SEARCH_PATTERN_LEN] = { 0 };
  UINT32               OptionLength                                              = sizeof (Option);
  DHCPv6_OPTION_IA_NA  *OptionPtr                                                = (DHCPv6_OPTION_IA_NA *)Option;
  UINT32               SearchPattern                                             = SEARCH_PATTERN;

  UINTN   SearchPatternLength = SEARCH_PATTERN_LEN;
  UINT8   *InnerOptionPtr     = NULL;
  UINT16  InnerOptionLength   = 0;

  OptionPtr->Header.Code = Dhcp6OptIana;
  // Inner length exactly equal to OptionLen - DHCP6_MIN_SIZE_OF_IA_NA
  OptionPtr->Header.Len  = HTONS (DHCP6_SIZE_OF_COMBINED_IAID_T1_T2 + (OptionLength - DHCP6_MIN_SIZE_OF_IA_NA));
  OptionPtr->Header.IAID = 0x12345678;
  OptionPtr->T1          = 0x11111111;
  OptionPtr->T2          = 0x22222222;
  CopyMem (OptionPtr->InnerOptions, &SearchPattern, SearchPatternLength);

  Status = Dhcp6SeekInnerOptionSafe (
             Dhcp6OptIana,
             Option,
             OptionLength,
             &InnerOptionPtr,
             &InnerOptionLength
             );
  ASSERT_EQ (Status, EFI_SUCCESS);
  ASSERT_EQ (InnerOptionLength, (UINT16)(OptionLength - DHCP6_MIN_SIZE_OF_IA_NA));
  ASSERT_EQ (CompareMem (InnerOptionPtr, &SearchPattern, SearchPatternLength), 0);
}

// Test Description:
// This test verifies that Dhcp6SeekInnerOptionSafe accepts an IATA option whose
// declared inner length exactly matches OptionLen - DHCP6_MIN_SIZE_OF_IA_TA.
TEST_F (Dhcp6SeekInnerOptionSafeTest, IATAInnerLenExactMatchExpectSuccess) {
  EFI_STATUS           Status;
  UINT8                Option[sizeof (DHCPv6_OPTION_IA_TA) + SEARCH_PATTERN_LEN] = { 0 };
  UINT32               OptionLength                                              = sizeof (Option);
  DHCPv6_OPTION_IA_TA  *OptionPtr                                                = (DHCPv6_OPTION_IA_TA *)Option;
  UINT32               SearchPattern                                             = SEARCH_PATTERN;

  UINTN   SearchPatternLength = SEARCH_PATTERN_LEN;
  UINT8   *InnerOptionPtr     = NULL;
  UINT16  InnerOptionLength   = 0;

  OptionPtr->Header.Code = Dhcp6OptIata;
  // Inner length exactly equal to OptionLen - DHCP6_MIN_SIZE_OF_IA_TA
  OptionPtr->Header.Len  = HTONS ((UINT16)(DHCP6_SIZE_OF_IAID + (OptionLength - DHCP6_MIN_SIZE_OF_IA_TA)));
  OptionPtr->Header.IAID = 0x12345678;
  CopyMem (OptionPtr->InnerOptions, &SearchPattern, SearchPatternLength);

  Status = Dhcp6SeekInnerOptionSafe (
             Dhcp6OptIata,
             Option,
             OptionLength,
             &InnerOptionPtr,
             &InnerOptionLength
             );
  ASSERT_EQ (Status, EFI_SUCCESS);
  ASSERT_EQ (InnerOptionLength, (UINT16)(OptionLength - DHCP6_MIN_SIZE_OF_IA_TA));
  ASSERT_EQ (CompareMem (InnerOptionPtr, &SearchPattern, SearchPatternLength), 0);
}

////////////////////////////////////////////////////////////////////////
// Dhcp6SeekStsOption Tests
////////////////////////////////////////////////////////////////////////

#define PACKET_SIZE  (1500)

class Dhcp6SeekStsOptionTest : public ::testing::Test {
public:
  DHCP6_INSTANCE Instance      = { 0 };
  EFI_DHCP6_PACKET *Packet     = NULL;
  EFI_DHCP6_CONFIG_DATA Config = { 0 };

protected:
  // Add any setup code if needed
  virtual void
  SetUp (
    )
  {
    // Allocate a packet
    Packet = (EFI_DHCP6_PACKET *)AllocateZeroPool (PACKET_SIZE);
    ASSERT_NE (Packet, nullptr);

    // Initialize the packet
    Packet->Size = PACKET_SIZE;

    Instance.Config = &Config;
  }

  // Add any cleanup code if needed
  virtual void
  TearDown (
    )
  {
    // Clean up any resources or variables
    FreePool (Packet);
  }
};

// Test Description:
// This test verifies that Dhcp6SeekStsOption returns EFI_DEVICE_ERROR when the option is invalid
// This verifies that the calling function is working as expected
TEST_F (Dhcp6SeekStsOptionTest, SeekIATAOptionExpectFail) {
  EFI_STATUS    Status;
  UINT8         *Option             = NULL;
  UINT32        SearchPattern       = SEARCH_PATTERN;
  UINT16        SearchPatternLength = SEARCH_PATTERN_LEN;
  UINT16        *Len                = NULL;
  EFI_DHCP6_IA  Ia;

  ZeroMem (&Ia, sizeof (Ia));
  Ia.Descriptor.Type                = DHCPV6_OPTION_IA_TA;
  Ia.IaAddressCount                 = 1;
  Ia.IaAddress[0].PreferredLifetime = 0xDEADBEEF;
  Ia.IaAddress[0].ValidLifetime     = 0xDEADAAAA;
  Ia.IaAddress[0].IpAddress         = mAllDhcpRelayAndServersAddress;

  Packet->Length = sizeof (EFI_DHCP6_HEADER);

  Option = Dhcp6SeekStsOptionTest::Packet->Dhcp6.Option;

  // Let's append the option to the packet
  Status = Dhcp6AppendOption (
             Dhcp6SeekStsOptionTest::Packet,
             &Option,
             Dhcp6OptStatusCode,
             HTONS (SearchPatternLength),
             (UINT8 *)&SearchPattern
             );
  ASSERT_EQ (Status, EFI_SUCCESS);

  // Inner option length - this will be overwritten later
  Len = (UINT16 *)(Option + 2);

  // Fill in the inner IA option
  Status = Dhcp6AppendIaOption (
             Dhcp6SeekStsOptionTest::Packet,
             &Option,
             &Ia,
             0x12345678,
             0x11111111,
             0x22222222
             );
  ASSERT_EQ (Status, EFI_SUCCESS);

  // overwrite the len of inner Ia option
  *Len = HTONS (3);

  Dhcp6SeekStsOptionTest::Instance.Config->IaDescriptor.Type = DHCPV6_OPTION_IA_TA;

  Option = NULL;
  Status = Dhcp6SeekStsOption (&(Dhcp6SeekStsOptionTest::Instance), Dhcp6SeekStsOptionTest::Packet, &Option);

  ASSERT_EQ (Status, EFI_DEVICE_ERROR);
}

// Test Description:
// This test verifies that Dhcp6SeekInnerOptionSafe returns EFI_SUCCESS when the IATA option size is invalid.
TEST_F (Dhcp6SeekStsOptionTest, SeekIANAOptionExpectSuccess) {
  EFI_STATUS    Status              = EFI_NOT_FOUND;
  UINT8         *Option             = NULL;
  UINT32        SearchPattern       = SEARCH_PATTERN;
  UINT16        SearchPatternLength = SEARCH_PATTERN_LEN;
  EFI_DHCP6_IA  Ia;

  ZeroMem (&Ia, sizeof (Ia));
  Ia.Descriptor.Type                = DHCPV6_OPTION_IA_NA;
  Ia.IaAddressCount                 = 1;
  Ia.IaAddress[0].PreferredLifetime = 0x11111111;
  Ia.IaAddress[0].ValidLifetime     = 0x22222222;
  Ia.IaAddress[0].IpAddress         = mAllDhcpRelayAndServersAddress;
  Packet->Length                    = sizeof (EFI_DHCP6_HEADER);

  Option = Dhcp6SeekStsOptionTest::Packet->Dhcp6.Option;

  Status = Dhcp6AppendOption (
             Dhcp6SeekStsOptionTest::Packet,
             &Option,
             Dhcp6OptStatusCode,
             HTONS (SearchPatternLength),
             (UINT8 *)&SearchPattern
             );
  ASSERT_EQ (Status, EFI_SUCCESS);

  Status = Dhcp6AppendIaOption (
             Dhcp6SeekStsOptionTest::Packet,
             &Option,
             &Ia,
             0x12345678,
             0x11111111,
             0x22222222
             );
  ASSERT_EQ (Status, EFI_SUCCESS);

  Dhcp6SeekStsOptionTest::Instance.Config->IaDescriptor.Type = DHCPV6_OPTION_IA_NA;

  Option = NULL;
  Status = Dhcp6SeekStsOption (&(Dhcp6SeekStsOptionTest::Instance), Dhcp6SeekStsOptionTest::Packet, &Option);

  ASSERT_EQ (Status, EFI_SUCCESS);
}

////////////////////////////////////////////////////////////////////////
// Dhcp6GetValidatedServerId Tests
////////////////////////////////////////////////////////////////////////

class Dhcp6GetValidatedServerIdTest : public ::testing::Test {
public:
  UINT8 *Buffer = NULL;
  EFI_DHCP6_PACKET *Packet;

protected:
  virtual void
  SetUp (
    )
  {
    Buffer = (UINT8 *)AllocateZeroPool (DHCP6_PACKET_MAX_LEN);
    ASSERT_NE (Buffer, (UINT8 *)NULL);

    Packet       = (EFI_DHCP6_PACKET *)Buffer;
    Packet->Size = DHCP6_PACKET_MAX_LEN;
  }

  virtual void
  TearDown (
    )
  {
    if (Buffer != NULL) {
      FreePool (Buffer);
    }
  }

  //
  // Build a ServerId option PadBytes past the start of the options, declaring
  // DeclaredLen octets of data while only DataPresent octets are in the packet.
  //
  UINT8 *
  BuildServerIdOption (
    UINTN   PadBytes,
    UINT16  DeclaredLen,
    UINT16  DataPresent
    )
  {
    UINT8  *Option;

    Option = Packet->Dhcp6.Option + PadBytes;
    WriteUnaligned16 ((UINT16 *)Option, HTONS (Dhcp6OptServerId));
    WriteUnaligned16 ((UINT16 *)(Option + 2), HTONS (DeclaredLen));
    SetMem (Option + 4, DataPresent, 0xA5);
    Packet->Length = (UINT32)(sizeof (EFI_DHCP6_HEADER) + PadBytes + 4 + DataPresent);
    return Option;
  }
};

// Test Description:
// A zero-length ServerId option is below the RFC 8415 minimum and must be rejected.
TEST_F (Dhcp6GetValidatedServerIdTest, LengthZeroExpectFail) {
  EFI_DHCP6_DUID  *ServerId = NULL;
  UINT8           *Option   = BuildServerIdOption (0, 0, 0);

  EXPECT_EQ (Dhcp6GetValidatedServerId (Packet, Option, &ServerId), EFI_DEVICE_ERROR);
  EXPECT_EQ (ServerId, (EFI_DHCP6_DUID *)NULL);
}

// Test Description:
// A ServerId DUID of 2 octets is one below the minimum and must be rejected.
TEST_F (Dhcp6GetValidatedServerIdTest, LengthTwoExpectFail) {
  EFI_DHCP6_DUID  *ServerId = NULL;
  UINT8           *Option   = BuildServerIdOption (0, 2, 2);

  EXPECT_EQ (Dhcp6GetValidatedServerId (Packet, Option, &ServerId), EFI_DEVICE_ERROR);
}

// Test Description:
// A ServerId DUID of exactly 3 octets is the minimum and must be accepted.
TEST_F (Dhcp6GetValidatedServerIdTest, LengthThreeExpectSuccess) {
  EFI_DHCP6_DUID  *ServerId = NULL;
  UINT8           *Option   = BuildServerIdOption (0, 3, 3);

  EXPECT_EQ (Dhcp6GetValidatedServerId (Packet, Option, &ServerId), EFI_SUCCESS);
  EXPECT_EQ ((UINT8 *)ServerId, Option + 2);
}

// Test Description:
// A ServerId DUID of exactly 130 octets is the maximum and must be accepted.
TEST_F (Dhcp6GetValidatedServerIdTest, LengthOneHundredThirtyExpectSuccess) {
  EFI_DHCP6_DUID  *ServerId = NULL;
  UINT8           *Option   = BuildServerIdOption (0, 130, 130);

  EXPECT_EQ (Dhcp6GetValidatedServerId (Packet, Option, &ServerId), EFI_SUCCESS);
  EXPECT_EQ (NTOHS (ReadUnaligned16 (&ServerId->Length)), 130);
}

// Test Description:
// A ServerId DUID of 131 octets is one above the maximum and must be rejected.
TEST_F (Dhcp6GetValidatedServerIdTest, LengthOneHundredThirtyOneExpectFail) {
  EFI_DHCP6_DUID  *ServerId = NULL;
  UINT8           *Option   = BuildServerIdOption (0, 131, 131);

  EXPECT_EQ (Dhcp6GetValidatedServerId (Packet, Option, &ServerId), EFI_DEVICE_ERROR);
}

// Test Description:
// A legal length whose data is not present in the packet must be rejected.
TEST_F (Dhcp6GetValidatedServerIdTest, TruncatedOptionDataExpectFail) {
  EFI_DHCP6_DUID  *ServerId = NULL;
  UINT8           *Option   = BuildServerIdOption (0, 130, 0);

  EXPECT_EQ (Dhcp6GetValidatedServerId (Packet, Option, &ServerId), EFI_DEVICE_ERROR);
  EXPECT_EQ (ServerId, (EFI_DHCP6_DUID *)NULL);
}

// Test Description:
// A legal length with one octet of data missing must be rejected.
TEST_F (Dhcp6GetValidatedServerIdTest, TruncatedOptionDataOffByOneExpectFail) {
  EFI_DHCP6_DUID  *ServerId = NULL;
  UINT8           *Option   = BuildServerIdOption (0, 10, 9);

  EXPECT_EQ (Dhcp6GetValidatedServerId (Packet, Option, &ServerId), EFI_DEVICE_ERROR);
}

// Test Description:
// An option whose 4-octet header is cut short must be rejected before its
// length field is read.
TEST_F (Dhcp6GetValidatedServerIdTest, TruncatedOptionHeaderExpectFail) {
  EFI_DHCP6_DUID  *ServerId = NULL;
  UINT8           *Option   = BuildServerIdOption (0, 10, 10);

  Packet->Length = (UINT32)(sizeof (EFI_DHCP6_HEADER) + 2);
  EXPECT_EQ (Dhcp6GetValidatedServerId (Packet, Option, &ServerId), EFI_DEVICE_ERROR);
}

// Test Description:
// The largest declared length must not wrap the bounds arithmetic.
TEST_F (Dhcp6GetValidatedServerIdTest, LengthMaxUint16ExpectFail) {
  EFI_DHCP6_DUID  *ServerId = NULL;
  UINT8           *Option   = BuildServerIdOption (0, 0xFFFF, 130);

  EXPECT_EQ (Dhcp6GetValidatedServerId (Packet, Option, &ServerId), EFI_DEVICE_ERROR);
}

// Test Description:
// An option that starts at an odd offset must be parsed correctly.
TEST_F (Dhcp6GetValidatedServerIdTest, UnalignedOptionExpectSuccess) {
  EFI_DHCP6_DUID  *ServerId = NULL;
  UINT8           *Option   = BuildServerIdOption (1, 130, 130);

  EXPECT_EQ (Dhcp6GetValidatedServerId (Packet, Option, &ServerId), EFI_SUCCESS);
  EXPECT_EQ (NTOHS (ReadUnaligned16 (&ServerId->Length)), 130);
}

// Test Description:
// An option pointer outside the packet must be rejected.
TEST_F (Dhcp6GetValidatedServerIdTest, OptionOutsidePacketExpectFail) {
  EFI_DHCP6_DUID  *ServerId = NULL;
  UINT8           *Option   = BuildServerIdOption (0, 10, 10);

  EXPECT_EQ (Dhcp6GetValidatedServerId (Packet, Option + Packet->Length, &ServerId), EFI_DEVICE_ERROR);
  EXPECT_EQ (Dhcp6GetValidatedServerId (Packet, (UINT8 *)Packet, &ServerId), EFI_DEVICE_ERROR);
}

// Test Description:
// A packet whose Length exceeds its own buffer must be rejected.
TEST_F (Dhcp6GetValidatedServerIdTest, PacketLengthExceedsSizeExpectFail) {
  EFI_DHCP6_DUID  *ServerId = NULL;
  UINT8           *Option   = BuildServerIdOption (0, 10, 10);

  Packet->Size = 16;
  EXPECT_EQ (Dhcp6GetValidatedServerId (Packet, Option, &ServerId), EFI_DEVICE_ERROR);
}

// Test Description:
// NULL parameters must be rejected.
TEST_F (Dhcp6GetValidatedServerIdTest, NullParametersExpectInvalidParameter) {
  EFI_DHCP6_DUID  *ServerId = NULL;
  UINT8           *Option   = BuildServerIdOption (0, 10, 10);

  EXPECT_EQ (Dhcp6GetValidatedServerId (NULL, Option, &ServerId), EFI_INVALID_PARAMETER);
  EXPECT_EQ (Dhcp6GetValidatedServerId (Packet, NULL, &ServerId), EFI_INVALID_PARAMETER);
  EXPECT_EQ (Dhcp6GetValidatedServerId (Packet, Option, NULL), EFI_INVALID_PARAMETER);
}

////////////////////////////////////////////////////////////////////////
// Dhcp6GetValidatedOptionLen Tests
////////////////////////////////////////////////////////////////////////

class Dhcp6GetValidatedOptionLenTest : public Dhcp6GetValidatedServerIdTest {
};

// Test Description:
// A zero-length Client ID option at the end of the packet is within bounds and
// reports length 0, so the caller's length comparison can reject it.
TEST_F (Dhcp6GetValidatedOptionLenTest, ZeroLengthOptionExpectSuccess) {
  UINT16  OptLen  = 0xFFFF;
  UINT8   *Option = BuildServerIdOption (0, 0, 0);

  WriteUnaligned16 ((UINT16 *)Option, HTONS (Dhcp6OptClientId));
  EXPECT_EQ (Dhcp6GetValidatedOptionLen (Packet, Option, &OptLen), EFI_SUCCESS);
  EXPECT_EQ (OptLen, 0);
}

// Test Description:
// A Client ID option that declares more data than the packet holds must be rejected.
TEST_F (Dhcp6GetValidatedOptionLenTest, TruncatedOptionExpectFail) {
  UINT16  OptLen  = 0;
  UINT8   *Option = BuildServerIdOption (0, 14, 4);

  WriteUnaligned16 ((UINT16 *)Option, HTONS (Dhcp6OptClientId));
  EXPECT_EQ (Dhcp6GetValidatedOptionLen (Packet, Option, &OptLen), EFI_DEVICE_ERROR);
}

////////////////////////////////////////////////////////////////////////
// Dhcp6SeekOption / Dhcp6SeekPacketOption Tests
////////////////////////////////////////////////////////////////////////

//
// Copy the options into a heap buffer of exactly Length octets, so that
// AddressSanitizer reports any read past the end of the options.
//
static UINT8 *
Dhcp6TestExactCopy (
  const UINT8  *Source,
  UINT32       Length
  )
{
  UINT8  *Buffer;

  Buffer = (UINT8 *)malloc (Length);
  if (Buffer != NULL) {
    memcpy (Buffer, Source, Length);
  }

  return Buffer;
}

//
// Build a DHCPv6 packet whose buffer ends exactly at the end of the message.
//
static EFI_DHCP6_PACKET *
Dhcp6TestExactPacket (
  const UINT8  *Options,
  UINT32       OptionsLength
  )
{
  EFI_DHCP6_PACKET  *Packet;
  UINT32            Length;
  UINT32            Size;

  Length = (UINT32)sizeof (EFI_DHCP6_HEADER) + OptionsLength;
  Size   = (UINT32)OFFSET_OF (EFI_DHCP6_PACKET, Dhcp6) + Length;
  Packet = (EFI_DHCP6_PACKET *)malloc (Size);
  if (Packet != NULL) {
    memset (Packet, 0, Size);
    Packet->Size                     = Size;
    Packet->Length                   = Length;
    Packet->Dhcp6.Header.MessageType = Dhcp6MsgAdvertise;
    memcpy (Packet->Dhcp6.Option, Options, OptionsLength);
  }

  return Packet;
}

// Test Description:
// A trailing fragment shorter than an option header must not be read past the
// end of the buffer. The lookup must return NULL.
TEST (Dhcp6SeekOptionTest, TruncatedTrailingOptionHeaderExpectNull) {
  //
  // Empty Client ID option, then a 2-octet fragment (option-code only).
  //
  const UINT8  Raw[] = { 0x00, 0x01, 0x00, 0x00, 0x00, 0x05 };
  UINT8        *Buffer;

  Buffer = Dhcp6TestExactCopy (Raw, sizeof (Raw));
  ASSERT_NE (Buffer, (UINT8 *)NULL);
  EXPECT_EQ (Dhcp6SeekOption (Buffer, sizeof (Raw), Dhcp6OptServerId), (UINT8 *)NULL);
  free (Buffer);
}

// Test Description:
// A trailing fragment whose option-code matches the sought option must not be
// returned, because its option-len field is not present.
TEST (Dhcp6SeekOptionTest, TruncatedTrailingMatchingHeaderExpectNull) {
  const UINT8  Raw[] = { 0x00, 0x01, 0x00, 0x00, 0x00, 0x02 };
  UINT8        *Buffer;

  Buffer = Dhcp6TestExactCopy (Raw, sizeof (Raw));
  ASSERT_NE (Buffer, (UINT8 *)NULL);
  EXPECT_EQ (Dhcp6SeekOption (Buffer, sizeof (Raw), Dhcp6OptServerId), (UINT8 *)NULL);
  free (Buffer);
}

// Test Description:
// An option whose declared data runs past the end of the buffer must not be
// returned.
TEST (Dhcp6SeekOptionTest, TruncatedOptionDataExpectNull) {
  //
  // Server ID option that declares 5 octets but carries only 2.
  //
  const UINT8  Raw[] = { 0x00, 0x02, 0x00, 0x05, 0x01, 0x02 };
  UINT8        *Buffer;

  Buffer = Dhcp6TestExactCopy (Raw, sizeof (Raw));
  ASSERT_NE (Buffer, (UINT8 *)NULL);
  EXPECT_EQ (Dhcp6SeekOption (Buffer, sizeof (Raw), Dhcp6OptServerId), (UINT8 *)NULL);
  free (Buffer);
}

// Test Description:
// A truncated option before the sought option stops the walk, so the walk
// cannot be advanced past the end of the buffer.
TEST (Dhcp6SeekOptionTest, TruncatedOptionBeforeTargetExpectNull) {
  //
  // Client ID option that declares 0xFFFF octets, followed by a Server ID.
  //
  const UINT8  Raw[] = { 0x00, 0x01, 0xFF, 0xFF, 0x00, 0x02, 0x00, 0x03, 0x00, 0x01, 0x02 };
  UINT8        *Buffer;

  Buffer = Dhcp6TestExactCopy (Raw, sizeof (Raw));
  ASSERT_NE (Buffer, (UINT8 *)NULL);
  EXPECT_EQ (Dhcp6SeekOption (Buffer, sizeof (Raw), Dhcp6OptServerId), (UINT8 *)NULL);
  free (Buffer);
}

// Test Description:
// A well-formed option that ends exactly at the end of the buffer is found.
TEST (Dhcp6SeekOptionTest, OptionEndsAtBufferEndExpectFound) {
  const UINT8  Raw[] = { 0x00, 0x01, 0x00, 0x00, 0x00, 0x02, 0x00, 0x03, 0x00, 0x01, 0x02 };
  UINT8        *Buffer;

  Buffer = Dhcp6TestExactCopy (Raw, sizeof (Raw));
  ASSERT_NE (Buffer, (UINT8 *)NULL);
  EXPECT_EQ (Dhcp6SeekOption (Buffer, sizeof (Raw), Dhcp6OptServerId), Buffer + 4);
  free (Buffer);
}

// Test Description:
// An empty search window returns NULL without reading the buffer.
TEST (Dhcp6SeekOptionTest, ZeroLengthExpectNull) {
  UINT8  Raw[] = { 0x00, 0x02, 0x00, 0x00 };

  EXPECT_EQ (Dhcp6SeekOption (Raw, 0, Dhcp6OptServerId), (UINT8 *)NULL);
  EXPECT_EQ (Dhcp6SeekOption (NULL, sizeof (Raw), Dhcp6OptServerId), (UINT8 *)NULL);
}

// Test Description:
// A packet that ends with a truncated option header must not be read past the
// end of the packet buffer.
TEST (Dhcp6SeekPacketOptionTest, TruncatedTrailingOptionHeaderExpectNull) {
  const UINT8       Raw[] = { 0x00, 0x01, 0x00, 0x00, 0x00, 0x02 };
  EFI_DHCP6_PACKET  *Packet;

  Packet = Dhcp6TestExactPacket (Raw, sizeof (Raw));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6SeekPacketOption (Packet, Dhcp6OptServerId), (UINT8 *)NULL);
  free (Packet);
}

// Test Description:
// A well-formed option at the end of the packet is found.
TEST (Dhcp6SeekPacketOptionTest, ValidOptionExpectFound) {
  const UINT8       Raw[] = { 0x00, 0x01, 0x00, 0x00, 0x00, 0x02, 0x00, 0x03, 0x00, 0x01, 0x02 };
  EFI_DHCP6_PACKET  *Packet;

  Packet = Dhcp6TestExactPacket (Raw, sizeof (Raw));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6SeekPacketOption (Packet, Dhcp6OptServerId), Packet->Dhcp6.Option + 4);
  free (Packet);
}

// Test Description:
// A packet length shorter than the DHCPv6 message header is rejected before
// the option walk starts.
TEST (Dhcp6SeekPacketOptionTest, LengthBelowHeaderSizeExpectNull) {
  const UINT8       Raw[] = { 0x00, 0x02, 0x00, 0x00 };
  EFI_DHCP6_PACKET  *Packet;

  Packet = Dhcp6TestExactPacket (Raw, sizeof (Raw));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);
  Packet->Length = sizeof (EFI_DHCP6_HEADER) - 1;
  EXPECT_EQ (Dhcp6SeekPacketOption (Packet, Dhcp6OptServerId), (UINT8 *)NULL);
  free (Packet);
}

// Test Description:
// A packet length larger than the packet buffer is rejected before the option
// walk starts.
TEST (Dhcp6SeekPacketOptionTest, LengthExceedsSizeExpectNull) {
  const UINT8       Raw[] = { 0x00, 0x02, 0x00, 0x00 };
  EFI_DHCP6_PACKET  *Packet;

  Packet = Dhcp6TestExactPacket (Raw, sizeof (Raw));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);
  Packet->Length += 1;
  EXPECT_EQ (Dhcp6SeekPacketOption (Packet, Dhcp6OptServerId), (UINT8 *)NULL);
  Packet->Length -= 1;
  Packet->Size    = (UINT32)OFFSET_OF (EFI_DHCP6_PACKET, Dhcp6) - 1;
  EXPECT_EQ (Dhcp6SeekPacketOption (Packet, Dhcp6OptServerId), (UINT8 *)NULL);
  EXPECT_EQ (Dhcp6SeekPacketOption (NULL, Dhcp6OptServerId), (UINT8 *)NULL);
  free (Packet);
}

////////////////////////////////////////////////////////////////////////
// Dhcp6SeekIaOption bound Tests
////////////////////////////////////////////////////////////////////////

#define TEST_SEEK_IAID  0x11223344

//
// IA_NA option header followed by the IAID 0x11223344 in network order.
//
#define TEST_IA_NA_HEAD(Len)  0x00, DHCPV6_OPTION_IA_NA, 0x00, (Len), 0x11, 0x22, 0x33, 0x44

static EFI_DHCP6_IA_DESCRIPTOR  mSeekIaDesc = { DHCPV6_OPTION_IA_NA, TEST_SEEK_IAID };

// Test Description:
// A trailing fragment shorter than an option header must not be read past the
// end of the buffer, including the IAID that would follow it.
TEST (Dhcp6SeekIaOptionTest, TruncatedTrailingOptionHeaderExpectNull) {
  const UINT8  Raw[] = { 0x00, 0x01, 0x00, 0x00, 0x00, DHCPV6_OPTION_IA_NA, 0x00 };
  UINT8        *Buffer;

  Buffer = Dhcp6TestExactCopy (Raw, sizeof (Raw));
  ASSERT_NE (Buffer, (UINT8 *)NULL);
  EXPECT_EQ (Dhcp6SeekIaOption (Buffer, sizeof (Raw), &mSeekIaDesc), (UINT8 *)NULL);
  free (Buffer);
}

// Test Description:
// A matching IA option whose declared data runs past the end of the buffer
// must not be returned.
TEST (Dhcp6SeekIaOptionTest, TruncatedOptionDataExpectNull) {
  const UINT8  Raw[] = { TEST_IA_NA_HEAD (12), 0x00, 0x00, 0x00, 0x01 };
  UINT8        *Buffer;

  Buffer = Dhcp6TestExactCopy (Raw, sizeof (Raw));
  ASSERT_NE (Buffer, (UINT8 *)NULL);
  EXPECT_EQ (Dhcp6SeekIaOption (Buffer, sizeof (Raw), &mSeekIaDesc), (UINT8 *)NULL);
  free (Buffer);
}

// Test Description:
// An IA option at the end of the buffer with fewer data octets than an IAID
// is returned as malformed for the caller to reject, without reading the IAID
// past the end of the buffer.
TEST (Dhcp6SeekIaOptionTest, ShortIaOptionAtEndExpectReturnedForRejection) {
  const UINT8  Raw[] = { 0x00, 0x01, 0x00, 0x00, 0x00, DHCPV6_OPTION_IA_NA, 0x00, 0x02, 0x11, 0x22 };
  UINT8        *Buffer;

  Buffer = Dhcp6TestExactCopy (Raw, sizeof (Raw));
  ASSERT_NE (Buffer, (UINT8 *)NULL);
  EXPECT_EQ (Dhcp6SeekIaOption (Buffer, sizeof (Raw), &mSeekIaDesc), Buffer + 4);
  free (Buffer);
}

// Test Description:
// A truncated option before the IA option stops the walk, so the walk cannot
// be advanced past the end of the buffer.
TEST (Dhcp6SeekIaOptionTest, TruncatedOptionBeforeTargetExpectNull) {
  const UINT8  Raw[] = { 0x00, 0x01, 0xFF, 0xFF, TEST_IA_NA_HEAD (12), 0, 0, 0, 1, 0, 0, 0, 2 };
  UINT8        *Buffer;

  Buffer = Dhcp6TestExactCopy (Raw, sizeof (Raw));
  ASSERT_NE (Buffer, (UINT8 *)NULL);
  EXPECT_EQ (Dhcp6SeekIaOption (Buffer, sizeof (Raw), &mSeekIaDesc), (UINT8 *)NULL);
  free (Buffer);
}

// Test Description:
// A well-formed IA option that ends exactly at the end of the buffer is found
// after skipping an option of another type and an IA option of another IAID.
TEST (Dhcp6SeekIaOptionTest, OptionEndsAtBufferEndExpectFound) {
  //
  // Empty Client ID, an IA_NA with another IAID, then the IA_NA that is sought.
  //
  const UINT8  Head[]   = { 0x00, 0x01, 0x00, 0x00 };
  const UINT8  Other[]  = { 0x00, DHCPV6_OPTION_IA_NA, 0x00, 12, 0x55, 0x66, 0x77, 0x88, 0, 0, 0, 1, 0, 0, 0, 2 };
  const UINT8  Target[] = { TEST_IA_NA_HEAD (12), 0, 0, 0, 1, 0, 0, 0, 2 };
  UINT8        Raw[sizeof (Head) + sizeof (Other) + sizeof (Target)];
  UINT8        *Buffer;

  memcpy (Raw, Head, sizeof (Head));
  memcpy (Raw + sizeof (Head), Other, sizeof (Other));
  memcpy (Raw + sizeof (Head) + sizeof (Other), Target, sizeof (Target));
  Buffer = Dhcp6TestExactCopy (Raw, sizeof (Raw));
  ASSERT_NE (Buffer, (UINT8 *)NULL);
  EXPECT_EQ (Dhcp6SeekIaOption (Buffer, sizeof (Raw), &mSeekIaDesc), Buffer + 20);
  EXPECT_EQ (Dhcp6SeekIaOption (Buffer, 0, &mSeekIaDesc), (UINT8 *)NULL);
  EXPECT_EQ (Dhcp6SeekIaOption (NULL, sizeof (Raw), &mSeekIaDesc), (UINT8 *)NULL);
  free (Buffer);
}

////////////////////////////////////////////////////////////////////////
// Dhcp6ParseAddrOption bound Tests
////////////////////////////////////////////////////////////////////////

//
// IA Address option with 24 octets of data: address 2001:db8::<Last>,
// preferred-lifetime 100 and valid-lifetime 200.
//
#define TEST_IAADDR(Last)                                       \
  0x00, 0x05, 0x00, 24,                                         \
  0x20, 0x01, 0x0D, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, (Last), \
  0, 0, 0, 100, 0, 0, 0, 200

class Dhcp6ParseAddrOptionTest : public ::testing::Test {
protected:
  EFI_DHCP6_IA CurrentIa;
  EFI_DHCP6_IA_ADDRESS AddrBuf[4];

  virtual void
  SetUp (
    )
  {
    ZeroMem (&CurrentIa, sizeof (CurrentIa));
    ZeroMem (AddrBuf, sizeof (AddrBuf));
  }

  //
  // Run the count pass and the fill pass over an exact-size copy of Raw, and
  // check that both passes agree.
  //
  UINT32
  Parse (
    const UINT8  *Raw,
    UINT16       RawLen
    )
  {
    UINT8   *Buffer;
    UINT32  Count;
    UINT32  Filled;

    Buffer = Dhcp6TestExactCopy (Raw, RawLen);
    EXPECT_NE (Buffer, (UINT8 *)NULL);
    if (Buffer == NULL) {
      return 0;
    }

    Count = 0xFFFFFFFF;
    Dhcp6ParseAddrOption (&CurrentIa, Buffer, RawLen, &Count, NULL);
    EXPECT_LE (Count, (UINT32)ARRAY_SIZE (AddrBuf));
    Filled = 0xFFFFFFFF;
    Dhcp6ParseAddrOption (&CurrentIa, Buffer, RawLen, &Filled, AddrBuf);
    EXPECT_EQ (Count, Filled);
    free (Buffer);
    return Count;
  }
};

// Test Description:
// Well-formed IA Address options, one ending exactly at the end of the
// buffer, are all counted and copied.
TEST_F (Dhcp6ParseAddrOptionTest, ValidOptionsExpectAll) {
  const UINT8  Raw[] = { TEST_IAADDR (1), 0x00, 0x0D, 0x00, 0x00, TEST_IAADDR (2) };

  ASSERT_EQ (Parse (Raw, sizeof (Raw)), 2U);
  EXPECT_EQ (AddrBuf[0].IpAddress.Addr[15], 1);
  EXPECT_EQ (AddrBuf[0].PreferredLifetime, 100U);
  EXPECT_EQ (AddrBuf[0].ValidLifetime, 200U);
  EXPECT_EQ (AddrBuf[1].IpAddress.Addr[15], 2);
}

// Test Description:
// An IA Address option whose declared data runs past the end of the buffer
// stops the walk and is not counted.
TEST_F (Dhcp6ParseAddrOptionTest, TruncatedOptionDataExpectStop) {
  const UINT8  Raw[] = { TEST_IAADDR (1), 0x00, 0x05, 0x00, 24, 0x20, 0x01, 0x0D, 0xB8 };

  EXPECT_EQ (Parse (Raw, sizeof (Raw)), 1U);
}

// Test Description:
// A trailing fragment shorter than an option header stops the walk without
// reading past the end of the buffer.
TEST_F (Dhcp6ParseAddrOptionTest, TruncatedTrailingOptionHeaderExpectStop) {
  const UINT8  Raw[] = { TEST_IAADDR (1), 0x00, 0x05, 0x00 };

  EXPECT_EQ (Parse (Raw, sizeof (Raw)), 1U);
}

// Test Description:
// IA Address and other options with less data than an address and lifetimes
// are skipped without reading their missing fields past the end of the buffer.
TEST_F (Dhcp6ParseAddrOptionTest, ShortOptionsExpectSkipped) {
  const UINT8  Raw1[] = { 0x00, 0x05, 0x00, 0x00 };
  const UINT8  Raw2[] = { 0x00, 0x0D, 0x00, 0x02, 0x00, 0x00, TEST_IAADDR (3), 0x00, 0x05, 0x00, 4, 1, 2, 3, 4 };
  UINT32       Count;

  EXPECT_EQ (Parse (Raw1, sizeof (Raw1)), 0U);
  ASSERT_EQ (Parse (Raw2, sizeof (Raw2)), 1U);
  EXPECT_EQ (AddrBuf[0].IpAddress.Addr[15], 3);

  Count = 0xFFFFFFFF;
  Dhcp6ParseAddrOption (&CurrentIa, NULL, sizeof (Raw1), &Count, NULL);
  EXPECT_EQ (Count, 0U);
}

////////////////////////////////////////////////////////////////////////
// EfiDhcp6Parse bound Tests
////////////////////////////////////////////////////////////////////////

//
// EfiDhcp6Parse () only checks This for NULL, so any instance pointer works.
//
static EFI_DHCP6_PROTOCOL  mParseThis;

// Test Description:
// Well-formed options, the last ending exactly at the end of the packet, are
// all counted and returned in order.
TEST (EfiDhcp6ParseTest, ValidOptionsExpectAll) {
  const UINT8              Raw[] = { 0x00, 0x01, 0x00, 0x00, 0x00, 0x02, 0x00, 0x03, 0x00, 0x01, 0x02 };
  EFI_DHCP6_PACKET         *Packet;
  EFI_DHCP6_PACKET_OPTION  *List[2];
  UINT32                   Count;

  Packet = Dhcp6TestExactPacket (Raw, sizeof (Raw));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);
  Count = 0;
  EXPECT_EQ (EfiDhcp6Parse (&mParseThis, Packet, &Count, NULL), EFI_BUFFER_TOO_SMALL);
  EXPECT_EQ (Count, 2U);
  EXPECT_EQ (EfiDhcp6Parse (&mParseThis, Packet, &Count, List), EFI_SUCCESS);
  EXPECT_EQ ((UINT8 *)List[0], Packet->Dhcp6.Option);
  EXPECT_EQ ((UINT8 *)List[1], Packet->Dhcp6.Option + 4);
  free (Packet);
}

// Test Description:
// A trailing fragment shorter than an option header makes the packet
// malformed, and is not read past the end of the packet.
TEST (EfiDhcp6ParseTest, TruncatedTrailingOptionHeaderExpectInvalid) {
  const UINT8       Raw[] = { 0x00, 0x01, 0x00, 0x00, 0x00, 0x02, 0x00 };
  EFI_DHCP6_PACKET  *Packet;
  UINT32            Count;

  Packet = Dhcp6TestExactPacket (Raw, sizeof (Raw));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);
  Count = 0;
  EXPECT_EQ (EfiDhcp6Parse (&mParseThis, Packet, &Count, NULL), EFI_INVALID_PARAMETER);
  free (Packet);
}

// Test Description:
// An option whose declared data runs past the end of the packet makes the
// packet malformed, so no option pointer past the packet is returned.
TEST (EfiDhcp6ParseTest, TruncatedOptionDataExpectInvalid) {
  const UINT8              Raw[] = { 0x00, 0x01, 0x00, 0x00, 0x00, 0x02, 0xFF, 0xFF, 0x00, 0x01 };
  EFI_DHCP6_PACKET         *Packet;
  EFI_DHCP6_PACKET_OPTION  *List[4];
  UINT32                   Count;

  Packet = Dhcp6TestExactPacket (Raw, sizeof (Raw));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);
  Count = ARRAY_SIZE (List);
  EXPECT_EQ (EfiDhcp6Parse (&mParseThis, Packet, &Count, List), EFI_INVALID_PARAMETER);
  free (Packet);
}

// Test Description:
// Packet->Size includes the Size and Length fields, so a Length that only fits
// when they are ignored is rejected before any option is read.
TEST (EfiDhcp6ParseTest, LengthExceedsBufferExpectInvalid) {
  const UINT8       Raw[] = { 0x00, 0x01, 0x00, 0x00 };
  EFI_DHCP6_PACKET  *Packet;
  UINT32            Count;

  Packet = Dhcp6TestExactPacket (Raw, sizeof (Raw));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);
  Count           = 0;
  Packet->Length += 4;
  EXPECT_EQ (EfiDhcp6Parse (&mParseThis, Packet, &Count, NULL), EFI_INVALID_PARAMETER);
  Packet->Length -= 4;
  Packet->Size    = (UINT32)OFFSET_OF (EFI_DHCP6_PACKET, Dhcp6) - 1;
  EXPECT_EQ (EfiDhcp6Parse (&mParseThis, Packet, &Count, NULL), EFI_INVALID_PARAMETER);
  free (Packet);
}

////////////////////////////////////////////////////////////////////////
// Advertise selection Tests
////////////////////////////////////////////////////////////////////////

#define TEST_SOLICIT_XID  0x00ABCDEF
#define TEST_IAID         0x11223344

//
// Fixed system time for the code under test, which reads gRT->GetTime ().
//
static
EFI_STATUS
EFIAPI
Dhcp6TestGetTime (
  OUT EFI_TIME               *Time,
  OUT EFI_TIME_CAPABILITIES  *Capabilities OPTIONAL
  )
{
  ZeroMem (Time, sizeof (EFI_TIME));
  Time->Year  = 2026;
  Time->Month = 12;
  Time->Day   = 2;
  return EFI_SUCCESS;
}

typedef struct {
  BOOLEAN       ReplaceWithInvalidServerId;
  UINT32        ReplacementXid;
  EFI_STATUS    SelectStatus;
  EFI_STATUS    SendRequestStatus;
  UINTN         SelectCount;
} DHCP6_TEST_CALLBACK_CONTEXT;

//
// Build an Advertise message for TEST_SOLICIT_XID with a Client ID, a Server
// ID of ServerIdLength octets and an IA_NA that holds one IA Address.
//
static EFI_DHCP6_PACKET *
Dhcp6TestBuildAdvertise (
  UINT16  ServerIdLength
  )
{
  EFI_DHCP6_PACKET  *Packet;
  UINT8             *Cursor;
  UINT32            Length;
  UINT32            Size;

  Length = (UINT32)sizeof (EFI_DHCP6_HEADER) + (4 + 10) + (4 + ServerIdLength) + (4 + 12 + 4 + 24);
  Size   = (UINT32)OFFSET_OF (EFI_DHCP6_PACKET, Dhcp6) + Length;
  Packet = (EFI_DHCP6_PACKET *)AllocateZeroPool (Size);
  if (Packet == NULL) {
    return NULL;
  }

  Packet->Size                       = Size;
  Packet->Length                     = Length;
  Packet->Dhcp6.Header.MessageType   = Dhcp6MsgAdvertise;
  Packet->Dhcp6.Header.TransactionId = TEST_SOLICIT_XID;
  Cursor                             = Packet->Dhcp6.Option;

  //
  // Client Identifier, DUID-LL.
  //
  WriteUnaligned16 ((UINT16 *)Cursor, HTONS (Dhcp6OptClientId));
  WriteUnaligned16 ((UINT16 *)(Cursor + 2), HTONS (10));
  Cursor   += 4;
  Cursor[1] = 3;
  Cursor[3] = 1;
  Cursor   += 10;

  //
  // Server Identifier.
  //
  WriteUnaligned16 ((UINT16 *)Cursor, HTONS (Dhcp6OptServerId));
  WriteUnaligned16 ((UINT16 *)(Cursor + 2), HTONS (ServerIdLength));
  Cursor += 4;
  SetMem (Cursor, ServerIdLength, 0xA5);
  Cursor += ServerIdLength;

  //
  // IA_NA: IAID, T1, T2, then one IA Address option.
  //
  WriteUnaligned16 ((UINT16 *)Cursor, HTONS (Dhcp6OptIana));
  WriteUnaligned16 ((UINT16 *)(Cursor + 2), HTONS (12 + 4 + 24));
  WriteUnaligned32 ((UINT32 *)(Cursor + 4), HTONL (TEST_IAID));
  WriteUnaligned32 ((UINT32 *)(Cursor + 8), HTONL (100));
  WriteUnaligned32 ((UINT32 *)(Cursor + 12), HTONL (200));
  Cursor += 16;
  WriteUnaligned16 ((UINT16 *)Cursor, HTONS (Dhcp6OptIaAddr));
  WriteUnaligned16 ((UINT16 *)(Cursor + 2), HTONS (24));
  Cursor[4]  = 0x20;
  Cursor[5]  = 0x01;
  Cursor[6]  = 0x0D;
  Cursor[7]  = 0xB8;
  Cursor[19] = 0x01;
  WriteUnaligned32 ((UINT32 *)(Cursor + 20), HTONL (300));
  WriteUnaligned32 ((UINT32 *)(Cursor + 24), HTONL (400));

  return Packet;
}

//
// Accept every received advertisement. On Dhcp6SelectAdvertise, optionally
// replace the selected advertisement with one whose Server ID is invalid
// and/or whose transaction ID is ReplacementXid, and return SelectStatus. On
// Dhcp6SendRequest, return SendRequestStatus.
//
static
EFI_STATUS
EFIAPI
Dhcp6TestCallback (
  IN  EFI_DHCP6_PROTOCOL  *This,
  IN  VOID                *Context,
  IN  EFI_DHCP6_STATE     CurrentState,
  IN  EFI_DHCP6_EVENT     Dhcp6Event,
  IN  EFI_DHCP6_PACKET    *Packet,
  OUT EFI_DHCP6_PACKET    **NewPacket OPTIONAL
  )
{
  DHCP6_TEST_CALLBACK_CONTEXT  *TestContext;

  TestContext = (DHCP6_TEST_CALLBACK_CONTEXT *)Context;
  if (Dhcp6Event == Dhcp6SelectAdvertise) {
    TestContext->SelectCount++;
    if ((TestContext->ReplaceWithInvalidServerId || (TestContext->ReplacementXid != 0)) && (NewPacket != NULL)) {
      //
      // A 2-octet DUID is below the RFC 8415 minimum.
      //
      *NewPacket = Dhcp6TestBuildAdvertise (TestContext->ReplaceWithInvalidServerId ? 2 : 10);
      if ((*NewPacket != NULL) && (TestContext->ReplacementXid != 0)) {
        (*NewPacket)->Dhcp6.Header.TransactionId = TestContext->ReplacementXid;
      }
    }

    return TestContext->SelectStatus;
  }

  if (Dhcp6Event == Dhcp6SendRequest) {
    return TestContext->SendRequestStatus;
  }

  return EFI_SUCCESS;
}

class Dhcp6AdvertiseSelectTest : public ::testing::Test {
public:
  DHCP6_INSTANCE Instance                     = { 0 };
  DHCP6_SERVICE Service                       = { 0 };
  EFI_DHCP6_CONFIG_DATA Config                = { 0 };
  EFI_SIMPLE_NETWORK_PROTOCOL Snp             = { 0 };
  EFI_SIMPLE_NETWORK_MODE SnpMode             = { 0 };
  EFI_RUNTIME_SERVICES RuntimeServices        = { 0 };
  EFI_RUNTIME_SERVICES *SavedRuntimeServices  = NULL;
  DHCP6_TEST_CALLBACK_CONTEXT CallbackContext = { 0 };
  DHCP6_TX_CB *SolicitTxCb                    = NULL;

protected:
  virtual void
  SetUp (
    )
  {
    EFI_DHCP6_PACKET  *Solicit;

    SavedRuntimeServices    = gRT;
    RuntimeServices.GetTime = Dhcp6TestGetTime;
    gRT                     = &RuntimeServices;

    Service.ClientId = (EFI_DHCP6_DUID *)AllocateZeroPool (sizeof (EFI_DHCP6_DUID) + 10);
    ASSERT_NE (Service.ClientId, (EFI_DHCP6_DUID *)NULL);
    Service.ClientId->Length      = 10;
    Service.ClientId->Duid[1]     = 3;
    Service.ClientId->Duid[3]     = 1;
    Service.Xid                   = 1;
    SnpMode.MediaPresentSupported = FALSE;
    Snp.Mode                      = &SnpMode;
    Service.Snp                   = &Snp;

    Config.IaDescriptor.Type = Dhcp6OptIana;
    Config.IaDescriptor.IaId = TEST_IAID;
    Config.Dhcp6Callback     = Dhcp6TestCallback;
    Config.CallbackContext   = &CallbackContext;

    Instance.Service = &Service;
    Instance.Config  = &Config;
    InitializeListHead (&Instance.TxList);
    InitializeListHead (&Instance.InfList);

    Instance.IaCb.Ia = (EFI_DHCP6_IA *)AllocateZeroPool (sizeof (EFI_DHCP6_IA));
    ASSERT_NE (Instance.IaCb.Ia, (EFI_DHCP6_IA *)NULL);
    Instance.IaCb.Ia->Descriptor = Config.IaDescriptor;
    Instance.IaCb.Ia->State      = Dhcp6Selecting;

    //
    // The outstanding Solicit, as Dhcp6SendSolicitMsg leaves it.
    //
    Solicit = (EFI_DHCP6_PACKET *)AllocateZeroPool (DHCP6_BASE_PACKET_SIZE);
    ASSERT_NE (Solicit, (EFI_DHCP6_PACKET *)NULL);
    Solicit->Size                       = DHCP6_BASE_PACKET_SIZE;
    Solicit->Length                     = sizeof (EFI_DHCP6_HEADER);
    Solicit->Dhcp6.Header.MessageType   = Dhcp6MsgSolicit;
    Solicit->Dhcp6.Header.TransactionId = TEST_SOLICIT_XID;

    SolicitTxCb = (DHCP6_TX_CB *)AllocateZeroPool (sizeof (DHCP6_TX_CB));
    ASSERT_NE (SolicitTxCb, (DHCP6_TX_CB *)NULL);
    SolicitTxCb->TxPacket = Solicit;
    SolicitTxCb->Xid      = TEST_SOLICIT_XID;
    SolicitTxCb->RetryExp = 1;
    InsertTailList (&Instance.TxList, &SolicitTxCb->Link);
  }

  virtual void
  TearDown (
    )
  {
    //
    // Frees the retry list, the cached advertisement and the unicast address.
    //
    Dhcp6CleanupSession (&Instance, EFI_ABORTED);
    FreePool (Instance.IaCb.Ia);
    FreePool (Service.ClientId);
    gRT              = SavedRuntimeServices;
    mUdpIoSendStatus = EFI_SUCCESS;
  }

  //
  // Return the only control block in the retry list, or NULL.
  //
  DHCP6_TX_CB *
  OnlyTxCb (
    )
  {
    if (IsListEmpty (&Instance.TxList) || (Instance.TxList.ForwardLink->ForwardLink != &Instance.TxList)) {
      return NULL;
    }

    return NET_LIST_USER_STRUCT (Instance.TxList.ForwardLink, DHCP6_TX_CB, Link);
  }
};

// Test Description:
// A callback-modified advertisement with an invalid Server ID is rejected
// before the Solicit is dequeued. The Solicit stays active, and a later valid
// advertisement advances the client to Dhcp6Requesting.
TEST_F (Dhcp6AdvertiseSelectTest, RejectModifiedAdvertiseThenAcceptValid) {
  EFI_DHCP6_PACKET  *Advertise;
  DHCP6_TX_CB       *TxCb;

  CallbackContext.ReplaceWithInvalidServerId = TRUE;
  Advertise                                  = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, Advertise), EFI_NOT_READY);
  FreePool (Advertise);

  EXPECT_EQ (CallbackContext.SelectCount, (UINTN)1);
  EXPECT_EQ (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance.AdPref, 0);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Selecting);
  EXPECT_EQ (OnlyTxCb (), SolicitTxCb);

  CallbackContext.ReplaceWithInvalidServerId = FALSE;
  Advertise                                  = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, Advertise), EFI_SUCCESS);
  FreePool (Advertise);

  EXPECT_EQ (CallbackContext.SelectCount, (UINTN)2);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Requesting);
  TxCb = OnlyTxCb ();
  ASSERT_NE (TxCb, (DHCP6_TX_CB *)NULL);
  EXPECT_EQ (TxCb->TxPacket->Dhcp6.Header.MessageType, (UINT32)Dhcp6MsgRequest);
}

// Test Description:
// When the advertisement is rejected after the first RT has elapsed, the next
// valid advertisement is still selected at once (RFC 8415 Section 18.2.1).
TEST_F (Dhcp6AdvertiseSelectTest, RejectAfterFirstRtKeepsSelectAny) {
  EFI_DHCP6_PACKET  *Advertise;

  SolicitTxCb->RetryCnt                      = 1;
  CallbackContext.ReplaceWithInvalidServerId = TRUE;
  Advertise                                  = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, Advertise), EFI_NOT_READY);
  FreePool (Advertise);

  EXPECT_EQ (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance.AdPref, 0xFF);
  EXPECT_EQ (OnlyTxCb (), SolicitTxCb);
}

// Test Description:
// When the timer selects a cached advertisement that the callback replaces
// with an invalid one, the Solicit is not freed and is retransmitted.
TEST_F (Dhcp6AdvertiseSelectTest, TimerRejectRetransmitsSolicit) {
  CallbackContext.ReplaceWithInvalidServerId = TRUE;
  Instance.AdSelect                          = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  SolicitTxCb->TickTime = SolicitTxCb->RetryExp;

  Dhcp6OnTimerTick (NULL, &Instance);

  EXPECT_EQ (CallbackContext.SelectCount, (UINTN)1);
  EXPECT_EQ (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance.AdPref, 0xFF);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Selecting);
  ASSERT_EQ (OnlyTxCb (), SolicitTxCb);
  EXPECT_EQ (SolicitTxCb->RetryCnt, (UINT32)1);
  EXPECT_TRUE (SolicitTxCb->SolicitRetry);
}

// Test Description:
// A replacement advertisement may carry a different transaction ID. When it
// is rejected after the first RT has elapsed, the Solicit is still found by
// its own transaction ID, so the next valid advertisement is selected at once.
TEST_F (Dhcp6AdvertiseSelectTest, RejectReplacementWithOtherXidKeepsSelectAny) {
  EFI_DHCP6_PACKET  *Advertise;

  SolicitTxCb->RetryCnt                      = 1;
  CallbackContext.ReplaceWithInvalidServerId = TRUE;
  CallbackContext.ReplacementXid             = TEST_SOLICIT_XID + 1;
  Advertise                                  = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, Advertise), EFI_NOT_READY);
  FreePool (Advertise);

  EXPECT_EQ (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance.AdPref, 0xFF);
  EXPECT_EQ (OnlyTxCb (), SolicitTxCb);
}

// Test Description:
// A replacement advertisement with a valid Server ID and valid IA data but a
// different transaction ID is not a response to the Solicit. It is discarded,
// no Request is queued and the Solicit stays active. A later valid
// advertisement with the Solicit transaction ID advances to Dhcp6Requesting.
TEST_F (Dhcp6AdvertiseSelectTest, RejectValidReplacementWithOtherXidThenAcceptValid) {
  EFI_DHCP6_PACKET  *Advertise;
  DHCP6_TX_CB       *TxCb;

  CallbackContext.ReplacementXid = TEST_SOLICIT_XID + 1;
  Advertise                      = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, Advertise), EFI_NOT_READY);
  FreePool (Advertise);

  EXPECT_EQ (CallbackContext.SelectCount, (UINTN)1);
  EXPECT_EQ (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance.AdPref, 0);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Selecting);
  ASSERT_EQ (OnlyTxCb (), SolicitTxCb);
  EXPECT_EQ (SolicitTxCb->TxPacket->Dhcp6.Header.MessageType, (UINT32)Dhcp6MsgSolicit);
  EXPECT_EQ (SolicitTxCb->Xid, (UINT32)TEST_SOLICIT_XID);

  CallbackContext.ReplacementXid = 0;
  Advertise                      = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, Advertise), EFI_SUCCESS);
  FreePool (Advertise);

  EXPECT_EQ (CallbackContext.SelectCount, (UINTN)2);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Requesting);
  TxCb = OnlyTxCb ();
  ASSERT_NE (TxCb, (DHCP6_TX_CB *)NULL);
  EXPECT_EQ (TxCb->TxPacket->Dhcp6.Header.MessageType, (UINT32)Dhcp6MsgRequest);
}

// Test Description:
// When the timer selects a cached advertisement that the callback replaces
// with a valid one carrying a different transaction ID, the replacement is
// discarded and the Solicit is retransmitted, not left stalled.
TEST_F (Dhcp6AdvertiseSelectTest, TimerRejectValidReplacementWithOtherXid) {
  CallbackContext.ReplacementXid = TEST_SOLICIT_XID + 1;
  Instance.AdSelect              = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  SolicitTxCb->TickTime = SolicitTxCb->RetryExp;

  Dhcp6OnTimerTick (NULL, &Instance);

  EXPECT_EQ (CallbackContext.SelectCount, (UINTN)1);
  EXPECT_EQ (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance.AdPref, 0xFF);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Selecting);
  ASSERT_EQ (OnlyTxCb (), SolicitTxCb);
  EXPECT_EQ (SolicitTxCb->RetryCnt, (UINT32)1);
  EXPECT_TRUE (SolicitTxCb->SolicitRetry);
}

// Test Description:
// When the Dhcp6SelectAdvertise callback fails, the Solicit is not dequeued.
// The timer keeps the existing handling: it counts the retry, keeps the
// cached advertisement and does not retransmit the Solicit. EFI_NOT_READY
// from the callback must not be mistaken for a discarded advertisement.
TEST_F (Dhcp6AdvertiseSelectTest, TimerSelectCallbackErrorKeepsRetryHandling) {
  CallbackContext.SelectStatus = EFI_NOT_READY;
  Instance.AdSelect            = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  SolicitTxCb->TickTime = SolicitTxCb->RetryExp;

  Dhcp6OnTimerTick (NULL, &Instance);

  EXPECT_EQ (CallbackContext.SelectCount, (UINTN)1);
  EXPECT_NE (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Selecting);
  ASSERT_EQ (OnlyTxCb (), SolicitTxCb);
  EXPECT_EQ (SolicitTxCb->RetryCnt, (UINT32)1);
  EXPECT_EQ (SolicitTxCb->TickTime, SolicitTxCb->RetryExp + 1);
  EXPECT_FALSE (SolicitTxCb->SolicitRetry);
}

// Test Description:
// When the Dhcp6SendRequest callback returns EFI_NOT_READY after the Solicit
// has been dequeued and freed, the session is cleaned up and the timer does
// not use the freed Solicit control block.
TEST_F (Dhcp6AdvertiseSelectTest, TimerSendRequestNotReadyEndsSession) {
  CallbackContext.SendRequestStatus = EFI_NOT_READY;
  Instance.AdSelect                 = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  SolicitTxCb->TickTime = SolicitTxCb->RetryExp;

  Dhcp6OnTimerTick (NULL, &Instance);

  EXPECT_EQ (CallbackContext.SelectCount, (UINTN)1);
  EXPECT_TRUE (IsListEmpty (&Instance.TxList));
  EXPECT_EQ (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Init);
  EXPECT_EQ (Instance.UdpSts, EFI_DEVICE_ERROR);
}

// Test Description:
// When the UDP transmit of the Request returns EFI_NOT_READY (transmit queue
// full) after the Solicit has been dequeued and freed, the session is cleaned
// up and the timer does not use the freed Solicit control block.
TEST_F (Dhcp6AdvertiseSelectTest, TimerTransmitNotReadyEndsSession) {
  mUdpIoSendStatus  = EFI_NOT_READY;
  Instance.AdSelect = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  SolicitTxCb->TickTime = SolicitTxCb->RetryExp;

  Dhcp6OnTimerTick (NULL, &Instance);

  EXPECT_EQ (CallbackContext.SelectCount, (UINTN)1);
  EXPECT_TRUE (IsListEmpty (&Instance.TxList));
  EXPECT_EQ (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Init);
  EXPECT_EQ (Instance.UdpSts, EFI_DEVICE_ERROR);
}
