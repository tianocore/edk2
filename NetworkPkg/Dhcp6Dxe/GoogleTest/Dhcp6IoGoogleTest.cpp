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

// Test Description:
// A top-level Status Code option with option-len 0 has no status-code field
// (RFC 8415 Section 21.13). Dhcp6SeekStsOption rejects the message and does
// not return the option, so no caller reads the missing status code.
TEST_F (Dhcp6SeekStsOptionTest, TopLevelStatusCodeLenZeroExpectFail) {
  EFI_STATUS  Status;
  UINT8       *Option;
  UINT8       *Cursor;

  Cursor = Packet->Dhcp6.Option;
  WriteUnaligned16 ((UINT16 *)Cursor, HTONS (Dhcp6OptStatusCode));
  WriteUnaligned16 ((UINT16 *)(Cursor + 2), HTONS (0));
  Packet->Length = sizeof (EFI_DHCP6_HEADER) + 4;

  Instance.Config->IaDescriptor.Type = DHCPV6_OPTION_IA_NA;

  Option = (UINT8 *)Packet;
  Status = Dhcp6SeekStsOption (&Instance, Packet, &Option);

  EXPECT_EQ (Status, EFI_DEVICE_ERROR);
  EXPECT_EQ (Option, (UINT8 *)NULL);
}

// Test Description:
// A Status Code option inside the IA_NA with option-len 1 is malformed. It
// is rejected instead of reading the octet after the option as part of the
// status code.
TEST_F (Dhcp6SeekStsOptionTest, IaStatusCodeLenOneExpectFail) {
  EFI_STATUS  Status;
  UINT8       *Option;
  UINT8       *Cursor;

  //
  // IA_NA: IAID, T1, T2, then a Status Code option with one data octet.
  //
  Cursor = Packet->Dhcp6.Option;
  WriteUnaligned16 ((UINT16 *)Cursor, HTONS (Dhcp6OptIana));
  WriteUnaligned16 ((UINT16 *)(Cursor + 2), HTONS (12 + 4 + 1));
  WriteUnaligned32 ((UINT32 *)(Cursor + 4), HTONL (0x11223344));
  Cursor += 16;
  WriteUnaligned16 ((UINT16 *)Cursor, HTONS (Dhcp6OptStatusCode));
  WriteUnaligned16 ((UINT16 *)(Cursor + 2), HTONS (1));
  Cursor[4]      = 0x00;
  Packet->Length = sizeof (EFI_DHCP6_HEADER) + 4 + 12 + 4 + 1;

  Instance.Config->IaDescriptor.Type = DHCPV6_OPTION_IA_NA;
  Instance.Config->IaDescriptor.IaId = 0x11223344;

  Option = (UINT8 *)Packet;
  Status = Dhcp6SeekStsOption (&Instance, Packet, &Option);

  EXPECT_EQ (Status, EFI_DEVICE_ERROR);
  EXPECT_EQ (Option, (UINT8 *)NULL);
}

// Test Description:
// A top-level Status Code option with option-len 2 and value Success is
// accepted (boundary of the length check).
TEST_F (Dhcp6SeekStsOptionTest, StatusCodeLenTwoSuccessExpectSuccess) {
  EFI_STATUS  Status;
  UINT8       *Option;
  UINT8       *Cursor;

  Cursor = Packet->Dhcp6.Option;
  WriteUnaligned16 ((UINT16 *)Cursor, HTONS (Dhcp6OptStatusCode));
  WriteUnaligned16 ((UINT16 *)(Cursor + 2), HTONS (2));
  WriteUnaligned16 ((UINT16 *)(Cursor + 4), HTONS (Dhcp6StsSuccess));
  Packet->Length = sizeof (EFI_DHCP6_HEADER) + 4 + 2;

  Instance.Config->IaDescriptor.Type = DHCPV6_OPTION_IA_NA;

  Option = NULL;
  Status = Dhcp6SeekStsOption (&Instance, Packet, &Option);

  EXPECT_EQ (Status, EFI_SUCCESS);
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
// Dhcp6IsValidPacketLength Tests
////////////////////////////////////////////////////////////////////////

// Test Description:
// Packet->Length must cover the DHCPv6 message header and must not exceed the
// buffer described by Packet->Size.
TEST (Dhcp6IsValidPacketLengthTest, BoundariesExpectMatch) {
  const UINT8       Raw[] = { 0x00, 0x01, 0x00, 0x00 };
  EFI_DHCP6_PACKET  *Packet;
  UINT32            Length;

  EXPECT_FALSE (Dhcp6IsValidPacketLength (NULL));

  Packet = Dhcp6TestExactPacket (Raw, sizeof (Raw));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);
  Length = Packet->Length;

  EXPECT_TRUE (Dhcp6IsValidPacketLength (Packet));

  Packet->Length = sizeof (EFI_DHCP6_HEADER);
  EXPECT_TRUE (Dhcp6IsValidPacketLength (Packet));

  Packet->Length = sizeof (EFI_DHCP6_HEADER) - 1;
  EXPECT_FALSE (Dhcp6IsValidPacketLength (Packet));

  Packet->Length = Length + 1;
  EXPECT_FALSE (Dhcp6IsValidPacketLength (Packet));

  Packet->Length = Length;
  Packet->Size   = (UINT32)OFFSET_OF (EFI_DHCP6_PACKET, Dhcp6) - 1;
  EXPECT_FALSE (Dhcp6IsValidPacketLength (Packet));

  free (Packet);
}

////////////////////////////////////////////////////////////////////////
// Dhcp6SeekStsOption packet length Tests
////////////////////////////////////////////////////////////////////////

//
// Call Dhcp6SeekStsOption() for an IA_NA client with Packet.
//
static EFI_STATUS
Dhcp6TestSeekStsOption (
  EFI_DHCP6_PACKET  *Packet,
  UINT8             **Option
  )
{
  DHCP6_INSTANCE         Instance;
  EFI_DHCP6_CONFIG_DATA  Config;

  ZeroMem (&Instance, sizeof (Instance));
  ZeroMem (&Config, sizeof (Config));
  Config.IaDescriptor.Type = DHCPV6_OPTION_IA_NA;
  Config.IaDescriptor.IaId = 0x11223344;
  Instance.Config          = &Config;

  return Dhcp6SeekStsOption (&Instance, Packet, Option);
}

// Test Description:
// A packet, for example one supplied by a user callback, whose Length runs
// past its buffer is rejected before the IA option walk. Without the check,
// the walk reads the next option header past the end of the buffer.
TEST (Dhcp6SeekStsOptionLengthTest, LengthExceedsSizeExpectFail) {
  const UINT8       Raw[] = { 0x00, 0x01, 0x00, 0x00 };
  EFI_DHCP6_PACKET  *Packet;
  UINT8             *Option;

  Packet = Dhcp6TestExactPacket (Raw, sizeof (Raw));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);
  Packet->Length += (UINT32)DHCP6_SIZE_OF_COMBINED_CODE_AND_LEN;

  Option = (UINT8 *)Packet;
  EXPECT_EQ (Dhcp6TestSeekStsOption (Packet, &Option), EFI_DEVICE_ERROR);
  EXPECT_EQ (Option, (UINT8 *)NULL);
  free (Packet);
}

// Test Description:
// A packet whose Length is shorter than the DHCPv6 message header is rejected.
// Without the check, the options field length underflows and the IA option
// walk runs past the end of the buffer.
TEST (Dhcp6SeekStsOptionLengthTest, LengthBelowHeaderSizeExpectFail) {
  const UINT8       Raw[] = { 0x00, 0x01, 0x00, 0x00 };
  EFI_DHCP6_PACKET  *Packet;
  UINT8             *Option;

  Packet = Dhcp6TestExactPacket (Raw, sizeof (Raw));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);
  Packet->Length = sizeof (EFI_DHCP6_HEADER) - 1;

  Option = (UINT8 *)Packet;
  EXPECT_EQ (Dhcp6TestSeekStsOption (Packet, &Option), EFI_DEVICE_ERROR);
  EXPECT_EQ (Option, (UINT8 *)NULL);
  free (Packet);
}

// Test Description:
// A consistent packet with no Status Code and no IA option is accepted
// (regression guard for the length check).
TEST (Dhcp6SeekStsOptionLengthTest, ValidLengthNoStatusExpectSuccess) {
  const UINT8       Raw[] = { 0x00, 0x01, 0x00, 0x00 };
  EFI_DHCP6_PACKET  *Packet;
  UINT8             *Option;

  Packet = Dhcp6TestExactPacket (Raw, sizeof (Raw));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);

  Option = (UINT8 *)Packet;
  EXPECT_EQ (Dhcp6TestSeekStsOption (Packet, &Option), EFI_SUCCESS);
  EXPECT_EQ (Option, (UINT8 *)NULL);
  free (Packet);
}

// Test Description:
// An IA_NA option whose data is shorter than an IAID is malformed. The
// message is rejected and the IA option is not returned, so that the caller
// does not read the IA data as a status code.
TEST (Dhcp6SeekStsOptionLengthTest, ShortIaOptionExpectOptionNull) {
  //
  // IA_NA, option-len 2, data 0x0005 (would read as UseMulticast).
  //
  const UINT8       Raw[] = { 0x00, 0x03, 0x00, 0x02, 0x00, 0x05 };
  EFI_DHCP6_PACKET  *Packet;
  UINT8             *Option;

  Packet = Dhcp6TestExactPacket (Raw, sizeof (Raw));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);

  Option = (UINT8 *)Packet;
  EXPECT_EQ (Dhcp6TestSeekStsOption (Packet, &Option), EFI_DEVICE_ERROR);
  EXPECT_EQ (Option, (UINT8 *)NULL);
  free (Packet);
}

// Test Description:
// An IA_NA option with the client's IAID but no room for T1 and T2 is
// malformed. The message is rejected and the IA option is not returned.
TEST (Dhcp6SeekStsOptionLengthTest, IaWithoutT1T2ExpectOptionNull) {
  //
  // IA_NA, option-len 4, data = IAID 0x11223344 only.
  //
  const UINT8       Raw[] = { 0x00, 0x03, 0x00, 0x04, 0x11, 0x22, 0x33, 0x44 };
  EFI_DHCP6_PACKET  *Packet;
  UINT8             *Option;

  Packet = Dhcp6TestExactPacket (Raw, sizeof (Raw));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);

  Option = (UINT8 *)Packet;
  EXPECT_EQ (Dhcp6TestSeekStsOption (Packet, &Option), EFI_DEVICE_ERROR);
  EXPECT_EQ (Option, (UINT8 *)NULL);
  free (Packet);
}

////////////////////////////////////////////////////////////////////////
// Dhcp6UpdateIaInfo packet length Tests
////////////////////////////////////////////////////////////////////////

//
// Call Dhcp6UpdateIaInfo() for an IA_NA client with Packet. The current
// callers pass only a packet whose length is already checked, so these tests
// call the function directly. An over-read is reported by AddressSanitizer.
//
static EFI_STATUS
Dhcp6TestUpdateIaInfo (
  EFI_DHCP6_PACKET  *Packet
  )
{
  DHCP6_INSTANCE         Instance;
  EFI_DHCP6_CONFIG_DATA  Config;

  ZeroMem (&Instance, sizeof (Instance));
  ZeroMem (&Config, sizeof (Config));
  Config.IaDescriptor.Type = DHCPV6_OPTION_IA_NA;
  Config.IaDescriptor.IaId = 0x11223344;
  Instance.Config          = &Config;

  return Dhcp6UpdateIaInfo (&Instance, Packet);
}

// Test Description:
// A packet whose Length runs past its buffer is rejected before the IA option
// walk. Without the check, the walk reads the next option header past the end
// of the buffer.
TEST (Dhcp6UpdateIaInfoLengthTest, LengthExceedsSizeExpectFail) {
  const UINT8       Raw[] = { 0x00, 0x01, 0x00, 0x00 };
  EFI_DHCP6_PACKET  *Packet;

  Packet = Dhcp6TestExactPacket (Raw, sizeof (Raw));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);
  Packet->Length += (UINT32)DHCP6_SIZE_OF_COMBINED_CODE_AND_LEN;

  EXPECT_EQ (Dhcp6TestUpdateIaInfo (Packet), EFI_DEVICE_ERROR);
  free (Packet);
}

// Test Description:
// A packet whose Length is shorter than the DHCPv6 message header is rejected.
// Without the check, the options field length underflows and the IA option
// walk runs past the end of the buffer.
TEST (Dhcp6UpdateIaInfoLengthTest, LengthBelowHeaderSizeExpectFail) {
  const UINT8       Raw[] = { 0x00, 0x01, 0x00, 0x00 };
  EFI_DHCP6_PACKET  *Packet;

  Packet = Dhcp6TestExactPacket (Raw, sizeof (Raw));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);
  Packet->Length = sizeof (EFI_DHCP6_HEADER) - 1;

  EXPECT_EQ (Dhcp6TestUpdateIaInfo (Packet), EFI_DEVICE_ERROR);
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
  BOOLEAN             ReplaceWithInvalidServerId;
  UINT32              ReplacementXid;
  EFI_STATUS          SelectStatus;
  EFI_STATUS          SendRequestStatus;
  UINTN               SelectCount;
  UINT32              RcvdReplacementXid;
  EFI_STATUS          RcvdStatus;
  UINTN               RcvdCount;
  EFI_DHCP6_PACKET    *RcvdReplacement;
  EFI_DHCP6_PACKET    *SelectReplacement;
  UINTN               RcvdReplyCount;
  EFI_DHCP6_PACKET    *ReplyReplacement;
  EFI_DHCP6_PACKET    *RcvdReplacementPacket;
} DHCP6_TEST_CALLBACK_CONTEXT;

//
// The client DUID of the Advertise selection fixture (Service.ClientId), a
// DUID-LL of 10 octets.
//
static CONST UINT8  mTestClientDuid[10] = { 0x00, 0x03, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };

//
// Build an Advertise message for TEST_SOLICIT_XID with a Client ID of
// ClientIdLength octets, a Server ID of ServerIdLength octets and an IA_NA
// that holds one IA Address. The Client ID data starts with the fixture
// client DUID. Octets past its 10 octets are zero.
//
static EFI_DHCP6_PACKET *
Dhcp6TestBuildAdvertiseEx (
  UINT16  ClientIdLength,
  UINT16  ServerIdLength
  )
{
  EFI_DHCP6_PACKET  *Packet;
  UINT8             *Cursor;
  UINT32            Length;
  UINT32            Size;

  Length = (UINT32)sizeof (EFI_DHCP6_HEADER) + (4 + ClientIdLength) + (4 + ServerIdLength) + (4 + 12 + 4 + 24);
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
  WriteUnaligned16 ((UINT16 *)(Cursor + 2), HTONS (ClientIdLength));
  Cursor += 4;
  CopyMem (Cursor, mTestClientDuid, MIN ((UINTN)ClientIdLength, sizeof (mTestClientDuid)));
  Cursor += ClientIdLength;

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
// Build an Advertise message for TEST_SOLICIT_XID with the fixture client
// DUID, a Server ID of ServerIdLength octets and one IA Address.
//
static EFI_DHCP6_PACKET *
Dhcp6TestBuildAdvertise (
  UINT16  ServerIdLength
  )
{
  return Dhcp6TestBuildAdvertiseEx ((UINT16)sizeof (mTestClientDuid), ServerIdLength);
}

//
// Append an option with option-len Len to the end of *Packet. The packet is
// reallocated so that no spare space follows the new option, so a read past
// the declared option data is a read past the allocation. Data may be NULL,
// in which case the option data is zero-filled.
//
static EFI_DHCP6_PACKET *
Dhcp6TestAppendRawOption (
  EFI_DHCP6_PACKET  *Packet,
  UINT16            Code,
  UINT16            Len,
  CONST UINT8       *Data
  )
{
  EFI_DHCP6_PACKET  *NewPacket;
  UINT8             *Cursor;
  UINT32            Length;
  UINT32            Size;

  if (Packet == NULL) {
    return NULL;
  }

  Length    = Packet->Length + 4 + Len;
  Size      = (UINT32)OFFSET_OF (EFI_DHCP6_PACKET, Dhcp6) + Length;
  NewPacket = (EFI_DHCP6_PACKET *)AllocateZeroPool (Size);
  if (NewPacket == NULL) {
    FreePool (Packet);
    return NULL;
  }

  CopyMem (NewPacket, Packet, OFFSET_OF (EFI_DHCP6_PACKET, Dhcp6) + Packet->Length);
  Cursor = (UINT8 *)&NewPacket->Dhcp6.Header + Packet->Length;
  WriteUnaligned16 ((UINT16 *)Cursor, HTONS (Code));
  WriteUnaligned16 ((UINT16 *)(Cursor + 2), HTONS (Len));
  if ((Data != NULL) && (Len != 0)) {
    CopyMem (Cursor + 4, Data, Len);
  }

  NewPacket->Size   = Size;
  NewPacket->Length = Length;
  FreePool (Packet);
  return NewPacket;
}

//
// On Dhcp6RcvdAdvertise, optionally replace the received advertisement with
// RcvdReplacementPacket, or with a valid one whose transaction ID is
// RcvdReplacementXid, record the replacement in RcvdReplacement, and return
// RcvdStatus (EFI_SUCCESS by default, which accepts the advertisement). On
// Dhcp6SelectAdvertise, optionally replace the selected advertisement with
// one whose Server ID is invalid and/or whose transaction ID is
// ReplacementXid, and return SelectStatus. On Dhcp6SendRequest, return
// SendRequestStatus. On Dhcp6RcvdReply, optionally replace the received
// Reply with ReplyReplacement and return EFI_SUCCESS.
//
// When a callback replaces the packet, Dhcp6CallbackUser() frees the
// original, and the caller's packet pointer is updated to the replacement.
// The caller frees the current packet once (EFI_DHCP6_CALLBACK).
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
  if (Dhcp6Event == Dhcp6RcvdAdvertise) {
    TestContext->RcvdCount++;
    if ((TestContext->RcvdReplacementPacket != NULL) && (NewPacket != NULL)) {
      //
      // The driver takes ownership of the replacement packet.
      //
      *NewPacket                         = TestContext->RcvdReplacementPacket;
      TestContext->RcvdReplacement       = TestContext->RcvdReplacementPacket;
      TestContext->RcvdReplacementPacket = NULL;
    } else if ((TestContext->RcvdReplacementXid != 0) && (NewPacket != NULL)) {
      *NewPacket = Dhcp6TestBuildAdvertise (10);
      if (*NewPacket != NULL) {
        (*NewPacket)->Dhcp6.Header.TransactionId = TestContext->RcvdReplacementXid;
      }

      TestContext->RcvdReplacement = *NewPacket;
    }

    return TestContext->RcvdStatus;
  }

  if (Dhcp6Event == Dhcp6SelectAdvertise) {
    TestContext->SelectCount++;
    if ((TestContext->SelectReplacement != NULL) && (NewPacket != NULL)) {
      //
      // The driver takes ownership of the replacement packet.
      //
      *NewPacket                     = TestContext->SelectReplacement;
      TestContext->SelectReplacement = NULL;
    } else if ((TestContext->ReplaceWithInvalidServerId || (TestContext->ReplacementXid != 0)) && (NewPacket != NULL)) {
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

  if (Dhcp6Event == Dhcp6RcvdReply) {
    TestContext->RcvdReplyCount++;
    if ((TestContext->ReplyReplacement != NULL) && (NewPacket != NULL)) {
      //
      // The driver takes ownership of the replacement packet.
      //
      *NewPacket                    = TestContext->ReplyReplacement;
      TestContext->ReplyReplacement = NULL;
    }

    return EFI_SUCCESS;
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
    if (CallbackContext.ReplyReplacement != NULL) {
      FreePool (CallbackContext.ReplyReplacement);
    }

    if (CallbackContext.RcvdReplacementPacket != NULL) {
      FreePool (CallbackContext.RcvdReplacementPacket);
    }

    if (CallbackContext.SelectReplacement != NULL) {
      FreePool (CallbackContext.SelectReplacement);
    }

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
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, &Advertise), EFI_NOT_READY);
  FreePool (Advertise);

  EXPECT_EQ (CallbackContext.SelectCount, (UINTN)1);
  EXPECT_EQ (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance.AdPref, 0);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Selecting);
  EXPECT_EQ (OnlyTxCb (), SolicitTxCb);

  CallbackContext.ReplaceWithInvalidServerId = FALSE;
  Advertise                                  = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, &Advertise), EFI_SUCCESS);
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
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, &Advertise), EFI_NOT_READY);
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
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, &Advertise), EFI_NOT_READY);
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
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, &Advertise), EFI_NOT_READY);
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
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, &Advertise), EFI_SUCCESS);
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
// The Dhcp6RcvdAdvertise callback replaces the received advertisement with a
// valid one that carries a different transaction ID and accepts it. The
// cached advertisement therefore has the wrong transaction ID. Selection must
// take the transaction ID from the outstanding Solicit, discard the
// replacement and keep the Solicit active (review 261209, comment 1). A later
// valid advertisement advances the client to Dhcp6Requesting.
TEST_F (Dhcp6AdvertiseSelectTest, RejectRcvdReplacementWithOtherXidThenAcceptValid) {
  EFI_DHCP6_PACKET  *Advertise;
  DHCP6_TX_CB       *TxCb;

  CallbackContext.RcvdReplacementXid = TEST_SOLICIT_XID + 1;
  Advertise                          = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  //
  // Dhcp6CallbackUser() frees the original advertisement when the callback
  // replaces it, and hands the replacement back to the caller, which frees it
  // once.
  //
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, &Advertise), EFI_NOT_READY);
  ASSERT_NE (CallbackContext.RcvdReplacement, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Advertise, CallbackContext.RcvdReplacement);
  FreePool (Advertise);
  CallbackContext.RcvdReplacement = NULL;

  EXPECT_EQ (CallbackContext.RcvdCount, (UINTN)1);
  EXPECT_EQ (CallbackContext.SelectCount, (UINTN)1);
  EXPECT_EQ (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance.AdPref, 0);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Selecting);
  ASSERT_EQ (OnlyTxCb (), SolicitTxCb);
  EXPECT_EQ (SolicitTxCb->Xid, (UINT32)TEST_SOLICIT_XID);

  CallbackContext.RcvdReplacementXid = 0;
  Advertise                          = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, &Advertise), EFI_SUCCESS);
  FreePool (Advertise);

  EXPECT_EQ (CallbackContext.SelectCount, (UINTN)2);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Requesting);
  TxCb = OnlyTxCb ();
  ASSERT_NE (TxCb, (DHCP6_TX_CB *)NULL);
  EXPECT_EQ (TxCb->TxPacket->Dhcp6.Header.MessageType, (UINT32)Dhcp6MsgRequest);
}

// Test Description:
// The timer selects a cached advertisement whose transaction ID differs from
// the Solicit, as left by a Dhcp6RcvdAdvertise replacement. The advertisement
// is discarded and the Solicit is retransmitted, not left stalled.
TEST_F (Dhcp6AdvertiseSelectTest, TimerRejectCachedAdvertiseWithOtherXid) {
  Instance.AdSelect = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  Instance.AdSelect->Dhcp6.Header.TransactionId = TEST_SOLICIT_XID + 1;
  SolicitTxCb->TickTime                         = SolicitTxCb->RetryExp;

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
// With no outstanding Solicit, selection fails with EFI_DEVICE_ERROR, not
// EFI_NOT_READY (which means the advertisement was discarded), and leaves
// the cached advertisement alone.
TEST_F (Dhcp6AdvertiseSelectTest, SelectWithoutSolicitExpectDeviceError) {
  EFI_DHCP6_PACKET  *Advertise;

  RemoveEntryList (&SolicitTxCb->Link);
  FreePool (SolicitTxCb->TxPacket);
  FreePool (SolicitTxCb);
  SolicitTxCb = NULL;

  //
  // The Dhcp6RcvdAdvertise callback accepts the advertisement, so it is
  // cached and selected at once.
  //
  Advertise = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, &Advertise), EFI_DEVICE_ERROR);
  FreePool (Advertise);

  EXPECT_EQ (CallbackContext.SelectCount, (UINTN)0);
  EXPECT_NE (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Selecting);
}

//
// Server Unicast option (RFC 8415 Section 21.12): option-len must be 16.
//
static CONST UINT8  mTestUnicastAddr[16] = {
  0x20, 0x01, 0x0D, 0xB8, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x99
};

// Test Description:
// A Server Unicast option with option-len 0 as the last option of the
// advertisement is ignored. The client keeps using multicast, and nothing is
// read past the end of the packet (review 261209, comment 2).
TEST_F (Dhcp6AdvertiseSelectTest, ServerUnicastLenZeroAtEndIgnored) {
  EFI_DHCP6_PACKET  *Advertise;

  Advertise = Dhcp6TestAppendRawOption (Dhcp6TestBuildAdvertise (10), Dhcp6OptServerUnicast, 0, NULL);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, &Advertise), EFI_SUCCESS);
  FreePool (Advertise);

  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Requesting);
  EXPECT_EQ (Instance.Unicast, (EFI_IPv6_ADDRESS *)NULL);
}

// Test Description:
// A Server Unicast option with option-len 15 as the last option is ignored.
TEST_F (Dhcp6AdvertiseSelectTest, ServerUnicastLenShortIgnored) {
  EFI_DHCP6_PACKET  *Advertise;

  Advertise = Dhcp6TestAppendRawOption (Dhcp6TestBuildAdvertise (10), Dhcp6OptServerUnicast, 15, mTestUnicastAddr);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, &Advertise), EFI_SUCCESS);
  FreePool (Advertise);

  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Requesting);
  EXPECT_EQ (Instance.Unicast, (EFI_IPv6_ADDRESS *)NULL);
}

// Test Description:
// A Server Unicast option with option-len 17 is ignored.
TEST_F (Dhcp6AdvertiseSelectTest, ServerUnicastLenLongIgnored) {
  EFI_DHCP6_PACKET  *Advertise;
  UINT8             Data[17];

  CopyMem (Data, mTestUnicastAddr, sizeof (mTestUnicastAddr));
  Data[16]  = 0x01;
  Advertise = Dhcp6TestAppendRawOption (Dhcp6TestBuildAdvertise (10), Dhcp6OptServerUnicast, 17, Data);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, &Advertise), EFI_SUCCESS);
  FreePool (Advertise);

  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Requesting);
  EXPECT_EQ (Instance.Unicast, (EFI_IPv6_ADDRESS *)NULL);
}

// Test Description:
// A valid Server Unicast option (option-len 16) is used as the unicast
// destination.
TEST_F (Dhcp6AdvertiseSelectTest, ServerUnicastValidUsed) {
  EFI_DHCP6_PACKET  *Advertise;

  Advertise = Dhcp6TestAppendRawOption (Dhcp6TestBuildAdvertise (10), Dhcp6OptServerUnicast, 16, mTestUnicastAddr);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, &Advertise), EFI_SUCCESS);
  FreePool (Advertise);

  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Requesting);
  ASSERT_NE (Instance.Unicast, (EFI_IPv6_ADDRESS *)NULL);
  EXPECT_EQ (CompareMem (Instance.Unicast, mTestUnicastAddr, sizeof (mTestUnicastAddr)), 0);
}

// Test Description:
// The Dhcp6SelectAdvertise callback supplies an advertisement whose IA_NA
// ends with a Status Code option of option-len 1. This packet reaches
// Dhcp6UpdateIaInfo() without passing Dhcp6SeekStsOption(). The malformed
// option is rejected instead of reading past the end of the packet. The
// advertisement is discarded and the Solicit stays active (RFC 8415 Section
// 18.2.9), so no Request is sent and the session does not end.
TEST_F (Dhcp6AdvertiseSelectTest, SelectReplacementIaStatusCodeLenOneRejected) {
  EFI_DHCP6_PACKET  *Advertise;
  EFI_DHCP6_PACKET  *Replacement;
  EFI_DHCP6_IA      *OldIa;
  UINT8             *IaOpt;
  CONST UINT8       Data[1] = { 0x00 };

  //
  // The IA_NA is the last option built by Dhcp6TestBuildAdvertise (10): it
  // follows the Client ID (4 + 10) and the Server ID (4 + 10). Append the
  // Status Code after it and extend the IA_NA to cover it.
  //
  Replacement = Dhcp6TestAppendRawOption (Dhcp6TestBuildAdvertise (10), Dhcp6OptStatusCode, 1, Data);
  ASSERT_NE (Replacement, (EFI_DHCP6_PACKET *)NULL);
  IaOpt = Replacement->Dhcp6.Option + (4 + 10) + (4 + 10);
  ASSERT_EQ (NTOHS (ReadUnaligned16 ((UINT16 *)IaOpt)), (UINT16)Dhcp6OptIana);
  WriteUnaligned16 ((UINT16 *)(IaOpt + 2), HTONS (12 + 4 + 24 + 4 + 1));
  CallbackContext.SelectReplacement = Replacement;
  OldIa                             = Instance.IaCb.Ia;

  Advertise = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, &Advertise), EFI_NOT_READY);
  FreePool (Advertise);

  EXPECT_EQ (CallbackContext.SelectCount, (UINTN)1);
  EXPECT_EQ (CallbackContext.SelectReplacement, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance.IaCb.Ia, OldIa);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Selecting);
  EXPECT_EQ (OnlyTxCb (), SolicitTxCb);
}

//
// Offsets in the options field of Dhcp6TestBuildAdvertise (10): Client ID
// (4 + 10), Server ID (4 + 10), then the IA_NA. The IA Address option
// follows the IA_NA header, IAID, T1 and T2.
//
#define TEST_AD_IANA_OFFSET    ((4 + 10) + (4 + 10))
#define TEST_AD_IAADDR_OFFSET  (TEST_AD_IANA_OFFSET + 4 + 12)

//
// Hand Advertise, which has no usable IA, to Dhcp6HandleAdvertiseMsg(). The
// callback accepts it, so it is selected at once. Expect it to be discarded
// with the Solicit still active and the Ia unchanged (RFC 8415 Section
// 18.2.9). Then check that a valid advertisement still advances the client to
// Dhcp6Requesting, as from another server.
//
static VOID
Dhcp6TestExpectNoUsableIaDiscarded (
  DHCP6_INSTANCE               *Instance,
  DHCP6_TX_CB                  *SolicitTxCb,
  DHCP6_TEST_CALLBACK_CONTEXT  *CallbackContext,
  EFI_DHCP6_PACKET             *Advertise
  )
{
  EFI_DHCP6_IA  *OldIa;
  DHCP6_TX_CB   *TxCb;

  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  OldIa = Instance->IaCb.Ia;

  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (Instance, &Advertise), EFI_NOT_READY);
  FreePool (Advertise);

  EXPECT_EQ (CallbackContext->SelectCount, (UINTN)1);
  EXPECT_EQ (Instance->AdSelect, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance->AdPref, 0);
  EXPECT_EQ (Instance->IaCb.Ia, OldIa);
  EXPECT_EQ (Instance->IaCb.Ia->State, Dhcp6Selecting);
  ASSERT_FALSE (IsListEmpty (&Instance->TxList));
  TxCb = NET_LIST_USER_STRUCT (Instance->TxList.ForwardLink, DHCP6_TX_CB, Link);
  EXPECT_EQ (TxCb, SolicitTxCb);
  EXPECT_EQ (TxCb->Link.ForwardLink, &Instance->TxList);
  EXPECT_EQ (TxCb->Xid, (UINT32)TEST_SOLICIT_XID);

  Advertise = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (Instance, &Advertise), EFI_SUCCESS);
  FreePool (Advertise);

  EXPECT_EQ (CallbackContext->SelectCount, (UINTN)2);
  EXPECT_EQ (Instance->IaCb.Ia->State, Dhcp6Requesting);
  ASSERT_FALSE (IsListEmpty (&Instance->TxList));
  TxCb = NET_LIST_USER_STRUCT (Instance->TxList.ForwardLink, DHCP6_TX_CB, Link);
  EXPECT_EQ (TxCb->TxPacket->Dhcp6.Header.MessageType, (UINT32)Dhcp6MsgRequest);
}

// Test Description:
// An Advertise without an IA_NA for the client's IAID has no addresses. It
// is ignored and the Solicit continues (RFC 8415 Section 18.2.9).
TEST_F (Dhcp6AdvertiseSelectTest, NoIaDiscardedSolicitContinues) {
  EFI_DHCP6_PACKET  *Advertise;

  //
  // Turn the IA_NA into an unknown option, which is skipped.
  //
  Advertise = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  WriteUnaligned16 ((UINT16 *)(Advertise->Dhcp6.Option + TEST_AD_IANA_OFFSET), HTONS (0xFFFE));

  Dhcp6TestExpectNoUsableIaDiscarded (&Instance, SolicitTxCb, &CallbackContext, Advertise);
}

// Test Description:
// An Advertise whose IA_NA holds no IA Address option has no addresses. It is
// ignored and the Solicit continues (RFC 8415 Section 18.2.9).
TEST_F (Dhcp6AdvertiseSelectTest, IaWithoutAddressDiscardedSolicitContinues) {
  EFI_DHCP6_PACKET  *Advertise;

  //
  // Turn the IA Address into an unknown option inside the IA_NA.
  //
  Advertise = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  WriteUnaligned16 ((UINT16 *)(Advertise->Dhcp6.Option + TEST_AD_IAADDR_OFFSET), HTONS (0xFFFE));

  Dhcp6TestExpectNoUsableIaDiscarded (&Instance, SolicitTxCb, &CallbackContext, Advertise);
}

// Test Description:
// An IA Address option with 23 octets of data is too short (RFC 8415 Section
// 21.6) and is not used, which leaves the IA_NA without addresses. The
// Advertise is ignored and the Solicit continues.
TEST_F (Dhcp6AdvertiseSelectTest, IaAddressLen23DiscardedSolicitContinues) {
  EFI_DHCP6_PACKET  *Advertise;

  Advertise = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  WriteUnaligned16 ((UINT16 *)(Advertise->Dhcp6.Option + TEST_AD_IAADDR_OFFSET + 2), HTONS (23));

  Dhcp6TestExpectNoUsableIaDiscarded (&Instance, SolicitTxCb, &CallbackContext, Advertise);
}

// Test Description:
// An IA_NA with T1 greater than T2 (both non-zero) is discarded (RFC 8415
// Section 21.4), which leaves the Advertise without addresses. The Advertise
// is ignored and the Solicit continues.
TEST_F (Dhcp6AdvertiseSelectTest, IaT1GreaterThanT2DiscardedSolicitContinues) {
  EFI_DHCP6_PACKET  *Advertise;

  Advertise = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  WriteUnaligned32 ((UINT32 *)(Advertise->Dhcp6.Option + TEST_AD_IANA_OFFSET + 8), HTONL (300));
  WriteUnaligned32 ((UINT32 *)(Advertise->Dhcp6.Option + TEST_AD_IANA_OFFSET + 12), HTONL (200));

  Dhcp6TestExpectNoUsableIaDiscarded (&Instance, SolicitTxCb, &CallbackContext, Advertise);
}

// Test Description:
// When the timer selects a cached Advertise without a usable IA, it is
// discarded, the Solicit is not freed and is retransmitted, and the next
// valid advertisement is selected at once.
TEST_F (Dhcp6AdvertiseSelectTest, TimerNoIaRetransmitsSolicit) {
  Instance.AdSelect = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  WriteUnaligned16 ((UINT16 *)(Instance.AdSelect->Dhcp6.Option + TEST_AD_IANA_OFFSET), HTONS (0xFFFE));
  SolicitTxCb->TickTime = SolicitTxCb->RetryExp;

  Dhcp6OnTimerTick (NULL, &Instance);

  EXPECT_EQ (CallbackContext.SelectCount, (UINTN)1);
  EXPECT_EQ (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance.AdPref, 0xFF);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Selecting);
  ASSERT_EQ (OnlyTxCb (), SolicitTxCb);
  EXPECT_EQ (SolicitTxCb->RetryCnt, (UINT32)1);
  EXPECT_EQ (SolicitTxCb->TickTime, (UINT32)0);
  EXPECT_TRUE (SolicitTxCb->SolicitRetry);
}

// Test Description:
// A Preference option with option-len 0 as the last option is treated as
// absent (preference 0), so the advertisement is cached but not selected.
TEST_F (Dhcp6AdvertiseSelectTest, PreferenceLenZeroTreatedAsAbsent) {
  EFI_DHCP6_PACKET  *Advertise;

  CallbackContext.RcvdStatus = EFI_NOT_READY;
  Advertise                  = Dhcp6TestAppendRawOption (Dhcp6TestBuildAdvertise (10), Dhcp6OptPreference, 0, NULL);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, &Advertise), EFI_NOT_READY);
  FreePool (Advertise);

  EXPECT_NE (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance.AdPref, 0);
  EXPECT_EQ (CallbackContext.SelectCount, (UINTN)0);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Selecting);
  EXPECT_EQ (OnlyTxCb (), SolicitTxCb);
}

// Test Description:
// A Preference option with option-len 2 whose first octet is 255 is treated
// as absent, so it does not trigger immediate selection.
TEST_F (Dhcp6AdvertiseSelectTest, PreferenceLenTwoTreatedAsAbsent) {
  EFI_DHCP6_PACKET  *Advertise;
  CONST UINT8       Data[2] = { 0xFF, 0xFF };

  CallbackContext.RcvdStatus = EFI_NOT_READY;
  Advertise                  = Dhcp6TestAppendRawOption (Dhcp6TestBuildAdvertise (10), Dhcp6OptPreference, 2, Data);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, &Advertise), EFI_NOT_READY);
  FreePool (Advertise);

  EXPECT_NE (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance.AdPref, 0);
  EXPECT_EQ (CallbackContext.SelectCount, (UINTN)0);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Selecting);
  EXPECT_EQ (OnlyTxCb (), SolicitTxCb);
}

// Test Description:
// A valid Preference option of 255 selects the advertisement at once.
TEST_F (Dhcp6AdvertiseSelectTest, PreferenceValid255SelectsAtOnce) {
  EFI_DHCP6_PACKET  *Advertise;
  CONST UINT8       Data[1] = { 0xFF };

  CallbackContext.RcvdStatus = EFI_NOT_READY;
  Advertise                  = Dhcp6TestAppendRawOption (Dhcp6TestBuildAdvertise (10), Dhcp6OptPreference, 1, Data);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, &Advertise), EFI_SUCCESS);
  FreePool (Advertise);

  EXPECT_EQ (CallbackContext.SelectCount, (UINTN)1);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Requesting);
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

////////////////////////////////////////////////////////////////////////
// Packet ownership after a callback replacement (EFI_DHCP6_CALLBACK)
////////////////////////////////////////////////////////////////////////

#define TEST_OWN_XID   0x00123456
#define TEST_OWN_IAID  0x55667788

//
// Fixed system time for the code under test, which reads gRT->GetTime ().
//
static
EFI_STATUS
EFIAPI
Dhcp6OwnTestGetTime (
  OUT EFI_TIME               *Time,
  OUT EFI_TIME_CAPABILITIES  *Capabilities OPTIONAL
  )
{
  ZeroMem (Time, sizeof (EFI_TIME));
  Time->Year  = 2026;
  Time->Month = 12;
  Time->Day   = 24;
  return EFI_SUCCESS;
}

//
// Build a message of MessageType for TEST_OWN_XID with a Client ID that
// holds the fixture client DUID (a 10-octet DUID-LL), a 10-octet Server ID
// and an IA_NA that holds one IA Address. With RapidCommit, a Rapid Commit
// option follows.
//
static EFI_DHCP6_PACKET *
Dhcp6OwnTestBuildMessage (
  UINT8    MessageType,
  BOOLEAN  RapidCommit
  )
{
  EFI_DHCP6_PACKET  *Packet;
  UINT8             *Cursor;
  UINT32            Length;
  UINT32            Size;

  Length = (UINT32)sizeof (EFI_DHCP6_HEADER) + (4 + 10) + (4 + 10) + (4 + 12 + 4 + 24) + (RapidCommit ? 4 : 0);
  Size   = (UINT32)OFFSET_OF (EFI_DHCP6_PACKET, Dhcp6) + Length;
  Packet = (EFI_DHCP6_PACKET *)AllocateZeroPool (Size);
  if (Packet == NULL) {
    return NULL;
  }

  Packet->Size                       = Size;
  Packet->Length                     = Length;
  Packet->Dhcp6.Header.MessageType   = MessageType;
  Packet->Dhcp6.Header.TransactionId = TEST_OWN_XID;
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
  WriteUnaligned16 ((UINT16 *)(Cursor + 2), HTONS (10));
  Cursor += 4;
  SetMem (Cursor, 10, 0xA5);
  Cursor += 10;

  //
  // IA_NA: IAID, T1, T2, then one IA Address option.
  //
  WriteUnaligned16 ((UINT16 *)Cursor, HTONS (Dhcp6OptIana));
  WriteUnaligned16 ((UINT16 *)(Cursor + 2), HTONS (12 + 4 + 24));
  WriteUnaligned32 ((UINT32 *)(Cursor + 4), HTONL (TEST_OWN_IAID));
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
  Cursor += 4 + 24;

  if (RapidCommit) {
    WriteUnaligned16 ((UINT16 *)Cursor, HTONS (Dhcp6OptRapidCommit));
    WriteUnaligned16 ((UINT16 *)(Cursor + 2), HTONS (0));
  }

  return Packet;
}

typedef struct {
  EFI_STATUS          RcvdStatus;
  UINTN               RcvdCount;
  EFI_DHCP6_PACKET    *Replacement;
  EFI_DHCP6_PACKET    *ReplacementGiven;
} DHCP6_OWN_TEST_CONTEXT;

//
// On Dhcp6RcvdAdvertise and Dhcp6RcvdReply, optionally replace the received
// packet with Replacement, record it in ReplacementGiven, and return
// RcvdStatus. The driver takes ownership of the replacement.
//
static
EFI_STATUS
EFIAPI
Dhcp6OwnTestCallback (
  IN  EFI_DHCP6_PROTOCOL  *This,
  IN  VOID                *Context,
  IN  EFI_DHCP6_STATE     CurrentState,
  IN  EFI_DHCP6_EVENT     Dhcp6Event,
  IN  EFI_DHCP6_PACKET    *Packet,
  OUT EFI_DHCP6_PACKET    **NewPacket OPTIONAL
  )
{
  DHCP6_OWN_TEST_CONTEXT  *TestContext;

  TestContext = (DHCP6_OWN_TEST_CONTEXT *)Context;
  if ((Dhcp6Event != Dhcp6RcvdAdvertise) && (Dhcp6Event != Dhcp6RcvdReply)) {
    return EFI_SUCCESS;
  }

  TestContext->RcvdCount++;
  if ((TestContext->Replacement != NULL) && (NewPacket != NULL)) {
    *NewPacket                    = TestContext->Replacement;
    TestContext->ReplacementGiven = TestContext->Replacement;
    TestContext->Replacement      = NULL;
  }

  return TestContext->RcvdStatus;
}

//
// Free the data block of a NET_BUF built by Dhcp6TestWrapPacket().
//
static
VOID
EFIAPI
Dhcp6TestFreeWrapData (
  IN VOID  *Arg
  )
{
  FreePool (Arg);
}

//
// Return a NET_BUF that holds the DHCPv6 message of Packet, as UdpIo hands
// it to Dhcp6ReceivePacket(). Dhcp6ReceivePacket() frees the NET_BUF. The
// data block is an external fragment, so that it is freed with FreePool()
// and not through the boot services table, which is a mock here.
//
static NET_BUF *
Dhcp6TestWrapPacket (
  EFI_DHCP6_PACKET  *Packet
  )
{
  NET_BUF       *Nbuf;
  NET_FRAGMENT  Fragment;
  UINT8         *Data;

  Data = (UINT8 *)AllocateCopyPool (Packet->Length, &Packet->Dhcp6);
  if (Data == NULL) {
    return NULL;
  }

  Fragment.Bulk = Data;
  Fragment.Len  = Packet->Length;
  Nbuf          = NetbufFromExt (&Fragment, 1, 0, 0, Dhcp6TestFreeWrapData, Data);
  if (Nbuf == NULL) {
    FreePool (Data);
  }

  return Nbuf;
}

//
// A stateful instance registered on its service, with one outstanding
// Solicit, so that Dhcp6ReceivePacket() dispatches a message for
// TEST_OWN_XID to it.
//
class Dhcp6PacketOwnershipTest : public ::testing::Test {
public:
  DHCP6_INSTANCE Instance                    = { 0 };
  DHCP6_SERVICE Service                      = { 0 };
  EFI_DHCP6_CONFIG_DATA Config               = { 0 };
  EFI_RUNTIME_SERVICES RuntimeServices       = { 0 };
  EFI_RUNTIME_SERVICES *SavedRuntimeServices = NULL;
  DHCP6_OWN_TEST_CONTEXT CallbackContext     = { 0 };
  DHCP6_TX_CB *TxCb                          = NULL;

protected:
  virtual void
  SetUp (
    )
  {
    EFI_DHCP6_PACKET  *TxPacket;

    SavedRuntimeServices    = gRT;
    RuntimeServices.GetTime = Dhcp6OwnTestGetTime;
    gRT                     = &RuntimeServices;

    Service.ClientId = (EFI_DHCP6_DUID *)AllocateZeroPool (sizeof (EFI_DHCP6_DUID) + 10);
    ASSERT_NE (Service.ClientId, (EFI_DHCP6_DUID *)NULL);
    Service.ClientId->Length  = 10;
    Service.ClientId->Duid[1] = 3;
    Service.ClientId->Duid[3] = 1;
    InitializeListHead (&Service.Child);

    Config.IaDescriptor.Type = Dhcp6OptIana;
    Config.IaDescriptor.IaId = TEST_OWN_IAID;
    Config.Dhcp6Callback     = Dhcp6OwnTestCallback;
    Config.CallbackContext   = &CallbackContext;

    Instance.Service = &Service;
    Instance.Config  = &Config;
    InitializeListHead (&Instance.TxList);
    InitializeListHead (&Instance.InfList);
    InsertTailList (&Service.Child, &Instance.Link);

    Instance.IaCb.Ia = (EFI_DHCP6_IA *)AllocateZeroPool (sizeof (EFI_DHCP6_IA));
    ASSERT_NE (Instance.IaCb.Ia, (EFI_DHCP6_IA *)NULL);
    Instance.IaCb.Ia->Descriptor = Config.IaDescriptor;
    Instance.IaCb.Ia->State      = Dhcp6Selecting;

    TxPacket = (EFI_DHCP6_PACKET *)AllocateZeroPool (DHCP6_BASE_PACKET_SIZE);
    ASSERT_NE (TxPacket, (EFI_DHCP6_PACKET *)NULL);
    TxPacket->Size                       = DHCP6_BASE_PACKET_SIZE;
    TxPacket->Length                     = sizeof (EFI_DHCP6_HEADER);
    TxPacket->Dhcp6.Header.MessageType   = Dhcp6MsgSolicit;
    TxPacket->Dhcp6.Header.TransactionId = TEST_OWN_XID;

    TxCb = (DHCP6_TX_CB *)AllocateZeroPool (sizeof (DHCP6_TX_CB));
    ASSERT_NE (TxCb, (DHCP6_TX_CB *)NULL);
    TxCb->TxPacket = TxPacket;
    TxCb->Xid      = TEST_OWN_XID;
    TxCb->RetryExp = 1;
    InsertTailList (&Instance.TxList, &TxCb->Link);
  }

  virtual void
  TearDown (
    )
  {
    RemoveEntryList (&Instance.Link);

    //
    // Frees the retry list, the cached advertisement and the stored Reply.
    //
    Dhcp6CleanupSession (&Instance, EFI_ABORTED);
    if (CallbackContext.Replacement != NULL) {
      FreePool (CallbackContext.Replacement);
    }

    FreePool (Instance.IaCb.Ia);
    FreePool (Service.ClientId);
    gRT = SavedRuntimeServices;
  }

  //
  // Hand Packet to Dhcp6ReceivePacket() as a received datagram.
  //
  VOID
  Receive (
    EFI_DHCP6_PACKET  *Packet
    )
  {
    NET_BUF        *Wrap;
    UDP_END_POINT  EndPoint;

    ZeroMem (&EndPoint, sizeof (EndPoint));
    Wrap = Dhcp6TestWrapPacket (Packet);
    ASSERT_NE (Wrap, (NET_BUF *)NULL);
    Dhcp6ReceivePacket (Wrap, &EndPoint, EFI_SUCCESS, &Service);
  }
};

// Test Description:
// The Dhcp6RcvdAdvertise callback replaces the received advertisement and
// asks to collect more. The driver frees the received packet once, caches a
// copy of the replacement, and frees the replacement once. Before the fix,
// the received packet was freed twice and the replacement leaked.
TEST_F (Dhcp6PacketOwnershipTest, RcvdAdvertiseReplacementFreedOnce) {
  EFI_DHCP6_PACKET  *Advertise;

  CallbackContext.RcvdStatus  = EFI_NOT_READY;
  CallbackContext.Replacement = Dhcp6OwnTestBuildMessage (Dhcp6MsgAdvertise, FALSE);
  ASSERT_NE (CallbackContext.Replacement, (EFI_DHCP6_PACKET *)NULL);
  Advertise = Dhcp6OwnTestBuildMessage (Dhcp6MsgAdvertise, FALSE);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);

  Receive (Advertise);
  FreePool (Advertise);

  EXPECT_EQ (CallbackContext.RcvdCount, (UINTN)1);
  EXPECT_EQ (CallbackContext.Replacement, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_NE (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_NE (Instance.AdSelect, CallbackContext.ReplacementGiven);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Selecting);
  EXPECT_FALSE (IsListEmpty (&Instance.TxList));
}

// Test Description:
// The Dhcp6RcvdReply callback replaces the Reply to a Request. The driver
// frees the received packet once and the replacement once, and binds with
// the replacement.
TEST_F (Dhcp6PacketOwnershipTest, RcvdReplyReplacementFreedOnce) {
  EFI_DHCP6_PACKET  *Reply;

  TxCb->TxPacket->Dhcp6.Header.MessageType = Dhcp6MsgRequest;
  Instance.IaCb.Ia->State                  = Dhcp6Requesting;
  CallbackContext.Replacement              = Dhcp6OwnTestBuildMessage (Dhcp6MsgReply, FALSE);
  ASSERT_NE (CallbackContext.Replacement, (EFI_DHCP6_PACKET *)NULL);
  Reply = Dhcp6OwnTestBuildMessage (Dhcp6MsgReply, FALSE);
  ASSERT_NE (Reply, (EFI_DHCP6_PACKET *)NULL);

  Receive (Reply);
  FreePool (Reply);

  EXPECT_EQ (CallbackContext.RcvdCount, (UINTN)1);
  EXPECT_EQ (CallbackContext.Replacement, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Bound);
  EXPECT_NE (Instance.IaCb.Ia->ReplyPacket, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_TRUE (IsListEmpty (&Instance.TxList));
}

// Test Description:
// With Rapid Commit, a Reply in the Selecting state is handled through
// Dhcp6HandleAdvertiseMsg(). When the Dhcp6RcvdReply callback replaces it,
// the caller gets the replacement back and frees it once.
TEST_F (Dhcp6PacketOwnershipTest, RapidCommitReplyReplacementReturned) {
  EFI_DHCP6_PACKET  *Reply;

  Config.RapidCommit          = TRUE;
  CallbackContext.Replacement = Dhcp6OwnTestBuildMessage (Dhcp6MsgReply, TRUE);
  ASSERT_NE (CallbackContext.Replacement, (EFI_DHCP6_PACKET *)NULL);
  Reply = Dhcp6OwnTestBuildMessage (Dhcp6MsgReply, TRUE);
  ASSERT_NE (Reply, (EFI_DHCP6_PACKET *)NULL);

  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, &Reply), EFI_SUCCESS);
  EXPECT_EQ (Reply, CallbackContext.ReplacementGiven);
  FreePool (Reply);

  EXPECT_EQ (CallbackContext.RcvdCount, (UINTN)1);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Bound);
  EXPECT_TRUE (IsListEmpty (&Instance.TxList));
}

////////////////////////////////////////////////////////////////////////
// Client Identifier validation (RFC 8415 Sections 16.3 and 16.10)
////////////////////////////////////////////////////////////////////////

//
// Change the message type of Packet to Reply and return Packet.
//
static EFI_DHCP6_PACKET *
Dhcp6TestToReply (
  EFI_DHCP6_PACKET  *Packet
  )
{
  if (Packet != NULL) {
    Packet->Dhcp6.Header.MessageType = Dhcp6MsgReply;
  }

  return Packet;
}

//
// The Advertise selection fixture, with the instance registered on the
// service so that Dhcp6ReceivePacket() dispatches to it.
//
class Dhcp6ReceivePacketTest : public Dhcp6AdvertiseSelectTest {
protected:
  virtual void
  SetUp (
    )
  {
    Dhcp6AdvertiseSelectTest::SetUp ();
    InitializeListHead (&Service.Child);
    InsertTailList (&Service.Child, &Instance.Link);
  }

  virtual void
  TearDown (
    )
  {
    RemoveEntryList (&Instance.Link);
    Dhcp6AdvertiseSelectTest::TearDown ();
  }

  VOID
  Receive (
    EFI_DHCP6_PACKET  *Packet
    )
  {
    NET_BUF        *Wrap;
    UDP_END_POINT  EndPoint;

    ZeroMem (&EndPoint, sizeof (EndPoint));
    Wrap = Dhcp6TestWrapPacket (Packet);
    ASSERT_NE (Wrap, (NET_BUF *)NULL);
    Dhcp6ReceivePacket (Wrap, &EndPoint, EFI_SUCCESS, &Service);
  }
};

//
// Turn the Client ID option, the first option built by
// Dhcp6TestBuildAdvertiseEx(), into an unknown option. An unknown option is
// ignored (RFC 8415 Section 16), so the packet has no Client ID and every
// other offset stays the same.
//
static EFI_DHCP6_PACKET *
Dhcp6TestRemoveClientId (
  EFI_DHCP6_PACKET  *Packet
  )
{
  if (Packet != NULL) {
    WriteUnaligned16 ((UINT16 *)Packet->Dhcp6.Option, HTONS (0x7FFF));
  }

  return Packet;
}

//
// Change the last octet of the Client ID DUID built by
// Dhcp6TestBuildAdvertise(), which gives a different DUID of the same length.
//
static EFI_DHCP6_PACKET *
Dhcp6TestChangeClientId (
  EFI_DHCP6_PACKET  *Packet
  )
{
  UINT8  *Last;

  if (Packet != NULL) {
    Last  = &Packet->Dhcp6.Option[4 + sizeof (mTestClientDuid) - 1];
    *Last = (UINT8)(*Last ^ 0xFF);
  }

  return Packet;
}

class Dhcp6IsValidClientIdTest : public ::testing::Test {
public:
  EFI_DHCP6_DUID *ClientId = NULL;

protected:
  virtual void
  SetUp (
    )
  {
    ClientId = (EFI_DHCP6_DUID *)AllocateZeroPool (sizeof (EFI_DHCP6_DUID) + sizeof (mTestClientDuid));
    ASSERT_NE (ClientId, (EFI_DHCP6_DUID *)NULL);
    ClientId->Length = (UINT16)sizeof (mTestClientDuid);
    CopyMem (ClientId->Duid, mTestClientDuid, sizeof (mTestClientDuid));
  }

  virtual void
  TearDown (
    )
  {
    FreePool (ClientId);
  }

  //
  // Build a packet whose only option is a Client ID option of option-len
  // Len. The data starts with the client DUID. Octets past it are zero. The
  // buffer ends exactly at the end of the option, so that AddressSanitizer
  // reports a read past the option data. Free it with free().
  //
  EFI_DHCP6_PACKET *
  BuildClientIdPacket (
    UINT16  Code,
    UINT16  Len
    )
  {
    UINT8  Raw[4 + sizeof (mTestClientDuid) + 1];

    if ((UINTN)Len > sizeof (Raw) - 4) {
      return NULL;
    }

    ZeroMem (Raw, sizeof (Raw));
    WriteUnaligned16 ((UINT16 *)Raw, HTONS (Code));
    WriteUnaligned16 ((UINT16 *)(Raw + 2), HTONS (Len));
    CopyMem (Raw + 4, mTestClientDuid, MIN ((UINTN)Len, sizeof (mTestClientDuid)));
    return Dhcp6TestExactPacket (Raw, 4 + (UINT32)Len);
  }
};

// Test Description:
// A Client ID option that holds exactly the client DUID is valid.
TEST_F (Dhcp6IsValidClientIdTest, MatchExpectTrue) {
  EFI_DHCP6_PACKET  *Packet;

  Packet = BuildClientIdPacket (Dhcp6OptClientId, (UINT16)sizeof (mTestClientDuid));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_TRUE (Dhcp6IsValidClientId (Packet, ClientId));
  free (Packet);
}

// Test Description:
// A packet without a Client ID option is invalid (RFC 8415 Section 16.3).
TEST_F (Dhcp6IsValidClientIdTest, MissingExpectFalse) {
  EFI_DHCP6_PACKET  *Packet;

  Packet = BuildClientIdPacket (0x7FFF, (UINT16)sizeof (mTestClientDuid));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_FALSE (Dhcp6IsValidClientId (Packet, ClientId));
  free (Packet);
}

// Test Description:
// A Client ID option one octet shorter than the client DUID, at the end of
// the packet, is rejected by its length. The DUID comparison must not read
// past the end of the option (AddressSanitizer).
TEST_F (Dhcp6IsValidClientIdTest, ShorterLengthExpectFalse) {
  EFI_DHCP6_PACKET  *Packet;

  Packet = BuildClientIdPacket (Dhcp6OptClientId, (UINT16)(sizeof (mTestClientDuid) - 1));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_FALSE (Dhcp6IsValidClientId (Packet, ClientId));
  free (Packet);
}

// Test Description:
// A Client ID option one octet longer than the client DUID, which starts
// with the client DUID, is a different DUID.
TEST_F (Dhcp6IsValidClientIdTest, LongerSamePrefixExpectFalse) {
  EFI_DHCP6_PACKET  *Packet;

  Packet = BuildClientIdPacket (Dhcp6OptClientId, (UINT16)(sizeof (mTestClientDuid) + 1));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_FALSE (Dhcp6IsValidClientId (Packet, ClientId));
  free (Packet);
}

// Test Description:
// A Client ID option of the same length that holds a different DUID is
// invalid (RFC 8415 Section 16.3).
TEST_F (Dhcp6IsValidClientIdTest, SameLengthDifferentDuidExpectFalse) {
  EFI_DHCP6_PACKET  *Packet;

  Packet = BuildClientIdPacket (Dhcp6OptClientId, (UINT16)sizeof (mTestClientDuid));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);
  Dhcp6TestChangeClientId (Packet);
  EXPECT_FALSE (Dhcp6IsValidClientId (Packet, ClientId));
  free (Packet);
}

// Test Description:
// A packet whose Length does not fit in its buffer, as a callback may
// supply, is invalid.
TEST_F (Dhcp6IsValidClientIdTest, LengthExceedsSizeExpectFalse) {
  EFI_DHCP6_PACKET  *Packet;

  Packet = BuildClientIdPacket (Dhcp6OptClientId, (UINT16)sizeof (mTestClientDuid));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);
  Packet->Length = Packet->Size;
  EXPECT_FALSE (Dhcp6IsValidClientId (Packet, ClientId));
  free (Packet);
}

// Test Description:
// NULL parameters are rejected.
TEST_F (Dhcp6IsValidClientIdTest, NullParametersExpectFalse) {
  EFI_DHCP6_PACKET  *Packet;

  Packet = BuildClientIdPacket (Dhcp6OptClientId, (UINT16)sizeof (mTestClientDuid));
  ASSERT_NE (Packet, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_FALSE (Dhcp6IsValidClientId (NULL, ClientId));
  EXPECT_FALSE (Dhcp6IsValidClientId (Packet, NULL));
  free (Packet);
}

//
// The Dhcp6SelectAdvertise callback replaces the advertisement with
// Replacement, which RFC 8415 Section 16.3 says the client must discard.
// Expect it to be discarded before the Ia is updated and the Solicit is
// dequeued (review 261223, comment 1). Then check that the Solicit is still
// active and a valid advertisement advances the client to Dhcp6Requesting.
//
static VOID
Dhcp6TestExpectSelectReplacementRejected (
  DHCP6_INSTANCE               *Instance,
  DHCP6_TX_CB                  *SolicitTxCb,
  DHCP6_TEST_CALLBACK_CONTEXT  *CallbackContext,
  EFI_DHCP6_PACKET             *Replacement
  )
{
  EFI_DHCP6_PACKET  *Advertise;
  EFI_DHCP6_IA      *OldIa;
  DHCP6_TX_CB       *TxCb;

  ASSERT_NE (Replacement, (EFI_DHCP6_PACKET *)NULL);
  CallbackContext->SelectReplacement = Replacement;
  OldIa                              = Instance->IaCb.Ia;

  Advertise = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (Instance, &Advertise), EFI_NOT_READY);
  FreePool (Advertise);

  EXPECT_EQ (CallbackContext->SelectCount, (UINTN)1);
  EXPECT_EQ (CallbackContext->SelectReplacement, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance->AdSelect, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance->IaCb.Ia, OldIa);
  EXPECT_EQ (Instance->IaCb.Ia->State, Dhcp6Selecting);
  ASSERT_FALSE (IsListEmpty (&Instance->TxList));
  TxCb = NET_LIST_USER_STRUCT (Instance->TxList.ForwardLink, DHCP6_TX_CB, Link);
  EXPECT_EQ (TxCb, SolicitTxCb);
  EXPECT_EQ (TxCb->Link.ForwardLink, &Instance->TxList);

  Advertise = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (Instance, &Advertise), EFI_SUCCESS);
  FreePool (Advertise);

  EXPECT_EQ (CallbackContext->SelectCount, (UINTN)2);
  EXPECT_EQ (Instance->IaCb.Ia->State, Dhcp6Requesting);
  ASSERT_FALSE (IsListEmpty (&Instance->TxList));
  TxCb = NET_LIST_USER_STRUCT (Instance->TxList.ForwardLink, DHCP6_TX_CB, Link);
  EXPECT_EQ (TxCb->TxPacket->Dhcp6.Header.MessageType, (UINT32)Dhcp6MsgRequest);
  EXPECT_EQ (TxCb->Link.ForwardLink, &Instance->TxList);
}

// Test Description:
// A Dhcp6SelectAdvertise replacement without a Client ID is discarded.
TEST_F (Dhcp6AdvertiseSelectTest, SelectReplacementClientIdMissingRejected) {
  Dhcp6TestExpectSelectReplacementRejected (
    &Instance,
    SolicitTxCb,
    &CallbackContext,
    Dhcp6TestRemoveClientId (Dhcp6TestBuildAdvertise (10))
    );
}

// Test Description:
// A Dhcp6SelectAdvertise replacement whose Client ID is one octet shorter
// than the client DUID is discarded.
TEST_F (Dhcp6AdvertiseSelectTest, SelectReplacementClientIdLengthRejected) {
  Dhcp6TestExpectSelectReplacementRejected (
    &Instance,
    SolicitTxCb,
    &CallbackContext,
    Dhcp6TestBuildAdvertiseEx ((UINT16)(sizeof (mTestClientDuid) - 1), 10)
    );
}

// Test Description:
// A Dhcp6SelectAdvertise replacement whose Client ID holds a different DUID
// of the same length is discarded.
TEST_F (Dhcp6AdvertiseSelectTest, SelectReplacementClientIdDifferentDuidRejected) {
  Dhcp6TestExpectSelectReplacementRejected (
    &Instance,
    SolicitTxCb,
    &CallbackContext,
    Dhcp6TestChangeClientId (Dhcp6TestBuildAdvertise (10))
    );
}

// Test Description:
// The Dhcp6RcvdAdvertise callback replaces the received advertisement with
// one without a Client ID and accepts it. The cached advertisement is
// discarded at selection, the Solicit stays active, and a later valid
// advertisement advances the client to Dhcp6Requesting.
TEST_F (Dhcp6AdvertiseSelectTest, RcvdReplacementClientIdMissingRejected) {
  EFI_DHCP6_PACKET  *Advertise;
  DHCP6_TX_CB       *TxCb;

  CallbackContext.RcvdReplacementPacket = Dhcp6TestRemoveClientId (Dhcp6TestBuildAdvertise (10));
  ASSERT_NE (CallbackContext.RcvdReplacementPacket, (EFI_DHCP6_PACKET *)NULL);
  Advertise = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, &Advertise), EFI_NOT_READY);
  EXPECT_EQ (Advertise, CallbackContext.RcvdReplacement);
  FreePool (Advertise);

  EXPECT_EQ (CallbackContext.RcvdCount, (UINTN)1);
  EXPECT_EQ (CallbackContext.SelectCount, (UINTN)1);
  EXPECT_EQ (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Selecting);
  ASSERT_EQ (OnlyTxCb (), SolicitTxCb);

  Advertise = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Dhcp6HandleAdvertiseMsg (&Instance, &Advertise), EFI_SUCCESS);
  FreePool (Advertise);

  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Requesting);
  TxCb = OnlyTxCb ();
  ASSERT_NE (TxCb, (DHCP6_TX_CB *)NULL);
  EXPECT_EQ (TxCb->TxPacket->Dhcp6.Header.MessageType, (UINT32)Dhcp6MsgRequest);
}

// Test Description:
// A received Advertise without a Client ID, or whose Client ID holds a
// different DUID, is dropped by Dhcp6HandleStateful() before any callback.
// A later valid Advertise is still handled.
TEST_F (Dhcp6ReceivePacketTest, ReceivedAdvertiseClientIdInvalidDropped) {
  EFI_DHCP6_PACKET  *Advertise;

  CallbackContext.RcvdStatus = EFI_NOT_READY;

  Advertise = Dhcp6TestRemoveClientId (Dhcp6TestBuildAdvertise (10));
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  Receive (Advertise);
  FreePool (Advertise);

  Advertise = Dhcp6TestChangeClientId (Dhcp6TestBuildAdvertise (10));
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  Receive (Advertise);
  FreePool (Advertise);

  EXPECT_EQ (CallbackContext.RcvdCount, (UINTN)0);
  EXPECT_EQ (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);

  Advertise = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Advertise, (EFI_DHCP6_PACKET *)NULL);
  Receive (Advertise);
  FreePool (Advertise);

  EXPECT_EQ (CallbackContext.RcvdCount, (UINTN)1);
  EXPECT_NE (Instance.AdSelect, (EFI_DHCP6_PACKET *)NULL);
  EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Selecting);
  EXPECT_EQ (OnlyTxCb (), SolicitTxCb);
}

// Test Description:
// When the timer selects a cached advertisement whose Client ID holds a
// different DUID, it is discarded and the Solicit is retransmitted.
TEST_F (Dhcp6AdvertiseSelectTest, TimerSelectClientIdMismatchRetransmitsSolicit) {
  Instance.AdSelect = Dhcp6TestChangeClientId (Dhcp6TestBuildAdvertise (10));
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

//
// The Dhcp6RcvdReply callback replaces the Reply to a Request with
// Replacement, which RFC 8415 Section 16.10 says the client must discard.
// Expect the Reply to be ignored: the client stays in Dhcp6Requesting and the
// Request stays queued for retransmission. Then a valid Reply binds.
//
class Dhcp6ReplyReplacementTest : public Dhcp6ReceivePacketTest {
protected:
  virtual void
  SetUp (
    )
  {
    Dhcp6ReceivePacketTest::SetUp ();
    SolicitTxCb->TxPacket->Dhcp6.Header.MessageType = Dhcp6MsgRequest;
    Instance.IaCb.Ia->State                         = Dhcp6Requesting;
  }

  VOID
  ExpectRejected (
    EFI_DHCP6_PACKET  *Replacement
    )
  {
    EFI_DHCP6_PACKET  *Reply;

    ASSERT_NE (Replacement, (EFI_DHCP6_PACKET *)NULL);
    CallbackContext.ReplyReplacement = Dhcp6TestToReply (Replacement);

    Reply = Dhcp6TestToReply (Dhcp6TestBuildAdvertise (10));
    ASSERT_NE (Reply, (EFI_DHCP6_PACKET *)NULL);
    Receive (Reply);
    FreePool (Reply);

    EXPECT_EQ (CallbackContext.RcvdReplyCount, (UINTN)1);
    EXPECT_EQ (CallbackContext.ReplyReplacement, (EFI_DHCP6_PACKET *)NULL);
    EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Requesting);
    EXPECT_EQ (Instance.IaCb.Ia->ReplyPacket, (EFI_DHCP6_PACKET *)NULL);
    ASSERT_EQ (OnlyTxCb (), SolicitTxCb);
    EXPECT_EQ (SolicitTxCb->TxPacket->Dhcp6.Header.MessageType, (UINT32)Dhcp6MsgRequest);

    Reply = Dhcp6TestToReply (Dhcp6TestBuildAdvertise (10));
    ASSERT_NE (Reply, (EFI_DHCP6_PACKET *)NULL);
    Receive (Reply);
    FreePool (Reply);

    EXPECT_EQ (CallbackContext.RcvdReplyCount, (UINTN)2);
    EXPECT_EQ (Instance.IaCb.Ia->State, Dhcp6Bound);
    EXPECT_TRUE (IsListEmpty (&Instance.TxList));
  }
};

// Test Description:
// A Dhcp6RcvdReply replacement without a Client ID is ignored.
TEST_F (Dhcp6ReplyReplacementTest, ClientIdMissingIgnored) {
  ExpectRejected (Dhcp6TestRemoveClientId (Dhcp6TestBuildAdvertise (10)));
}

// Test Description:
// A Dhcp6RcvdReply replacement whose Client ID holds a different DUID is
// ignored.
TEST_F (Dhcp6ReplyReplacementTest, ClientIdDifferentDuidIgnored) {
  ExpectRejected (Dhcp6TestChangeClientId (Dhcp6TestBuildAdvertise (10)));
}

// Test Description:
// A Dhcp6RcvdReply replacement whose Server ID is below the DUID minimum is
// ignored.
TEST_F (Dhcp6ReplyReplacementTest, ServerIdInvalidIgnored) {
  ExpectRejected (Dhcp6TestBuildAdvertise (2));
}

// Test Description:
// A Dhcp6RcvdReply replacement with another transaction ID is ignored. The
// Request is not dequeued by the replacement's transaction ID, so the
// session does not end.
TEST_F (Dhcp6ReplyReplacementTest, OtherXidIgnored) {
  EFI_DHCP6_PACKET  *Replacement;

  Replacement = Dhcp6TestBuildAdvertise (10);
  ASSERT_NE (Replacement, (EFI_DHCP6_PACKET *)NULL);
  Replacement->Dhcp6.Header.TransactionId = TEST_SOLICIT_XID + 1;
  ExpectRejected (Replacement);
}

//
// Information-request exchange: Reply validation against the Client
// Identifier sent in the request (RFC 8415 Section 16.10, review 261223,
// comment 3).
//
static
EFI_STATUS
EFIAPI
Dhcp6TestInfoReplyCallback (
  IN EFI_DHCP6_PROTOCOL  *This,
  IN VOID                *Context,
  IN EFI_DHCP6_PACKET    *Packet
  )
{
  (*(UINTN *)Context)++;

  //
  // Keep the Information-request active, so the test can check that it is
  // still queued.
  //
  return EFI_NOT_READY;
}

class Dhcp6HandleStatelessTest : public Dhcp6ReceivePacketTest {
public:
  DHCP6_INF_CB *InfCb  = NULL;
  UINTN InfoReplyCount = 0;

protected:
  virtual void
  SetUp (
    )
  {
    Dhcp6ReceivePacketTest::SetUp ();

    //
    // The outstanding Information-request, as Dhcp6StartInfoRequest leaves it.
    //
    SolicitTxCb->TxPacket->Dhcp6.Header.MessageType = Dhcp6MsgInfoRequest;
    InfCb                                           = (DHCP6_INF_CB *)AllocateZeroPool (sizeof (DHCP6_INF_CB));
    ASSERT_NE (InfCb, (DHCP6_INF_CB *)NULL);
    InfCb->Xid             = TEST_SOLICIT_XID;
    InfCb->ReplyCallback   = Dhcp6TestInfoReplyCallback;
    InfCb->CallbackContext = &InfoReplyCount;
    InsertTailList (&Instance.InfList, &InfCb->Link);
  }

  virtual void
  TearDown (
    )
  {
    Dhcp6CleanupRetry (&Instance, DHCP6_PACKET_STATELESS);
    Dhcp6ReceivePacketTest::TearDown ();
  }

  //
  // Receive Reply for an Information-request sent with or without the
  // Client ID. Expect ReplyCallback to be called only if Accepted. In both
  // cases the Information-request stays queued.
  //
  VOID
  ExpectReply (
    BOOLEAN           SendClientId,
    EFI_DHCP6_PACKET  *Reply,
    BOOLEAN           Accepted
    )
  {
    ASSERT_NE (Reply, (EFI_DHCP6_PACKET *)NULL);
    InfCb->SendClientId = SendClientId;
    Receive (Dhcp6TestToReply (Reply));
    FreePool (Reply);

    EXPECT_EQ (InfoReplyCount, Accepted ? (UINTN)1 : (UINTN)0);
    ASSERT_FALSE (IsListEmpty (&Instance.InfList));
    EXPECT_EQ (NET_LIST_HEAD (&Instance.InfList, DHCP6_INF_CB, Link), InfCb);
    EXPECT_EQ (OnlyTxCb (), SolicitTxCb);
  }
};

// Test Description:
// The request carried the Client ID and the Reply echoes it: accepted.
TEST_F (Dhcp6HandleStatelessTest, SentAndMatchingAccepted) {
  ExpectReply (TRUE, Dhcp6TestBuildAdvertise (10), TRUE);
}

// Test Description:
// The request carried the Client ID and the Reply has none: dropped.
TEST_F (Dhcp6HandleStatelessTest, SentAndMissingDropped) {
  ExpectReply (TRUE, Dhcp6TestRemoveClientId (Dhcp6TestBuildAdvertise (10)), FALSE);
}

// Test Description:
// The request carried the Client ID and the Reply's Client ID is one octet
// shorter: dropped.
TEST_F (Dhcp6HandleStatelessTest, SentAndLengthMismatchDropped) {
  ExpectReply (TRUE, Dhcp6TestBuildAdvertiseEx ((UINT16)(sizeof (mTestClientDuid) - 1), 10), FALSE);
}

// Test Description:
// The request carried the Client ID and the Reply holds another DUID of the
// same length: dropped.
TEST_F (Dhcp6HandleStatelessTest, SentAndDifferentDuidDropped) {
  ExpectReply (TRUE, Dhcp6TestChangeClientId (Dhcp6TestBuildAdvertise (10)), FALSE);
}

// Test Description:
// The request did not carry the Client ID and the Reply has none: accepted.
TEST_F (Dhcp6HandleStatelessTest, NotSentAndAbsentAccepted) {
  ExpectReply (FALSE, Dhcp6TestRemoveClientId (Dhcp6TestBuildAdvertise (10)), TRUE);
}

// Test Description:
// The request did not carry the Client ID but the Reply has one: dropped.
TEST_F (Dhcp6HandleStatelessTest, NotSentAndPresentDropped) {
  ExpectReply (FALSE, Dhcp6TestBuildAdvertise (10), FALSE);
}
