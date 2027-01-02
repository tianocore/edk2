/** @file
  Google Test mocks for BaseLib

  Copyright (c) 2026, Intel Corporation. All rights reserved.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#ifndef MOCK_BASE_LIB_H_
#define MOCK_BASE_LIB_H_

#include <Library/GoogleTestLib.h>
#include <Library/FunctionMockLib.h>
extern "C" {
  #include <Base.h>
  #include <Library/BaseLib.h>
}

struct MockBaseLib {
  MOCK_INTERFACE_DECLARATION (MockBaseLib);

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    StrnLenS,
    (CONST CHAR16  *String,
     UINTN  MaxSize)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    StrnSizeS,
    (CONST CHAR16  *String,
     UINTN  MaxSize)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    StrCpyS,
    (CHAR16  *Destination,
     UINTN  DestMax,
     CONST CHAR16  *Source)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    StrnCpyS,
    (CHAR16  *Destination,
     UINTN  DestMax,
     CONST CHAR16  *Source,
     UINTN  Length)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    StrCatS,
    (CHAR16  *Destination,
     UINTN  DestMax,
     CONST CHAR16  *Source)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    StrnCatS,
    (CHAR16  *Destination,
     UINTN  DestMax,
     CONST CHAR16  *Source,
     UINTN  Length)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    StrDecimalToUintnS,
    (CONST CHAR16  *String,
     CHAR16  **EndPointer,
     UINTN  *Data)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    StrDecimalToUint64S,
    (CONST CHAR16  *String,
     CHAR16  **EndPointer,
     UINT64  *Data)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    StrHexToUintnS,
    (CONST CHAR16  *String,
     CHAR16  **EndPointer,
     UINTN  *Data)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    StrHexToUint64S,
    (CONST CHAR16  *String,
     CHAR16  **EndPointer,
     UINT64  *Data)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsciiStrnLenS,
    (CONST CHAR8  *String,
     UINTN  MaxSize)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsciiStrnSizeS,
    (CONST CHAR8  *String,
     UINTN  MaxSize)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    AsciiStrCpyS,
    (CHAR8  *Destination,
     UINTN  DestMax,
     CONST CHAR8  *Source)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    AsciiStrnCpyS,
    (CHAR8  *Destination,
     UINTN  DestMax,
     CONST CHAR8  *Source,
     UINTN  Length)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    AsciiStrCatS,
    (CHAR8  *Destination,
     UINTN  DestMax,
     CONST CHAR8  *Source)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    AsciiStrnCatS,
    (CHAR8  *Destination,
     UINTN  DestMax,
     CONST CHAR8  *Source,
     UINTN  Length)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    AsciiStrDecimalToUintnS,
    (CONST CHAR8  *String,
     CHAR8  **EndPointer,
     UINTN  *Data)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    AsciiStrDecimalToUint64S,
    (CONST CHAR8  *String,
     CHAR8  **EndPointer,
     UINT64  *Data)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    AsciiStrHexToUintnS,
    (CONST CHAR8  *String,
     CHAR8  **EndPointer,
     UINTN  *Data)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    AsciiStrHexToUint64S,
    (CONST CHAR8  *String,
     CHAR8  **EndPointer,
     UINT64  *Data)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    StrLen,
    (CONST CHAR16  *String)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    StrSize,
    (CONST CHAR16  *String)
    );

  MOCK_FUNCTION_DECLARATION (
    INTN,
    StrCmp,
    (CONST CHAR16  *FirstString,
     CONST CHAR16  *SecondString)
    );

  MOCK_FUNCTION_DECLARATION (
    INTN,
    StrnCmp,
    (CONST CHAR16  *FirstString,
     CONST CHAR16  *SecondString,
     UINTN  Length)
    );

  MOCK_FUNCTION_DECLARATION (
    CHAR16 *,
    StrStr,
    (CONST CHAR16  *String,
     CONST CHAR16  *SearchString)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    StrDecimalToUintn,
    (CONST CHAR16  *String)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    StrDecimalToUint64,
    (CONST CHAR16  *String)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    StrHexToUintn,
    (CONST CHAR16  *String)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    StrHexToUint64,
    (CONST CHAR16  *String)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    StrToIpv6Address,
    (CONST CHAR16  *String,
     CHAR16  **EndPointer,
     IPv6_ADDRESS  *Address,
     UINT8  *PrefixLength)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    StrToIpv4Address,
    (CONST CHAR16  *String,
     CHAR16  **EndPointer,
     IPv4_ADDRESS  *Address,
     UINT8  *PrefixLength)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    StrToGuid,
    (CONST CHAR16  *String,
     GUID  *Guid)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    StrHexToBytes,
    (CONST CHAR16  *String,
     UINTN  Length,
     UINT8  *Buffer,
     UINTN  MaxBufferSize)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    UnicodeStrToAsciiStrS,
    (CONST CHAR16  *Source,
     CHAR8  *Destination,
     UINTN  DestMax)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    UnicodeStrnToAsciiStrS,
    (CONST CHAR16  *Source,
     UINTN  Length,
     CHAR8  *Destination,
     UINTN  DestMax,
     UINTN  *DestinationLength)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsciiStrLen,
    (CONST CHAR8  *String)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsciiStrSize,
    (CONST CHAR8  *String)
    );

  MOCK_FUNCTION_DECLARATION (
    INTN,
    AsciiStrCmp,
    (CONST CHAR8  *FirstString,
     CONST CHAR8  *SecondString)
    );

  MOCK_FUNCTION_DECLARATION (
    INTN,
    AsciiStriCmp,
    (CONST CHAR8  *FirstString,
     CONST CHAR8  *SecondString)
    );

  MOCK_FUNCTION_DECLARATION (
    INTN,
    AsciiStrnCmp,
    (CONST CHAR8  *FirstString,
     CONST CHAR8  *SecondString,
     UINTN  Length)
    );

  MOCK_FUNCTION_DECLARATION (
    CHAR8 *,
    AsciiStrStr,
    (CONST CHAR8  *String,
     CONST CHAR8  *SearchString)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsciiStrDecimalToUintn,
    (CONST CHAR8  *String)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsciiStrDecimalToUint64,
    (CONST CHAR8  *String)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsciiStrHexToUintn,
    (CONST CHAR8  *String)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsciiStrHexToUint64,
    (CONST CHAR8  *String)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    AsciiStrToIpv6Address,
    (CONST CHAR8  *String,
     CHAR8  **EndPointer,
     IPv6_ADDRESS  *Address,
     UINT8  *PrefixLength)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    AsciiStrToIpv4Address,
    (CONST CHAR8  *String,
     CHAR8  **EndPointer,
     IPv4_ADDRESS  *Address,
     UINT8  *PrefixLength)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    AsciiStrToGuid,
    (CONST CHAR8  *String,
     GUID  *Guid)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    AsciiStrHexToBytes,
    (CONST CHAR8  *String,
     UINTN  Length,
     UINT8  *Buffer,
     UINTN  MaxBufferSize)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    AsciiStrToUnicodeStrS,
    (CONST CHAR8  *Source,
     CHAR16  *Destination,
     UINTN  DestMax)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    AsciiStrnToUnicodeStrS,
    (CONST CHAR8  *Source,
     UINTN  Length,
     CHAR16  *Destination,
     UINTN  DestMax,
     UINTN  *DestinationLength)
    );

  MOCK_FUNCTION_DECLARATION (
    CHAR16,
    CharToUpper,
    (CHAR16  Char)
    );

  MOCK_FUNCTION_DECLARATION (
    CHAR8,
    AsciiCharToUpper,
    (CHAR8  Chr)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    Base64Encode,
    (CONST UINT8  *Source,
     UINTN  SourceLength,
     CHAR8  *Destination,
     UINTN  *DestinationSize)
    );

  MOCK_FUNCTION_DECLARATION (
    RETURN_STATUS,
    Base64Decode,
    (CONST CHAR8  *Source,
     UINTN  SourceSize,
     UINT8  *Destination,
     UINTN  *DestinationSize)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT8,
    DecimalToBcd8,
    (UINT8  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT8,
    BcdToDecimal8,
    (UINT8  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    BOOLEAN,
    PathRemoveLastItem,
    (CHAR16  *Path)
    );

  MOCK_FUNCTION_DECLARATION (
    CHAR16 *,
    PathCleanUpDirectories,
    (CHAR16  *Path)
    );

  MOCK_FUNCTION_DECLARATION (
    BOOLEAN,
    IsNodeInList,
    (CONST LIST_ENTRY  *FirstEntry,
     CONST LIST_ENTRY  *SecondEntry)
    );

  MOCK_FUNCTION_DECLARATION (
    LIST_ENTRY *,
    InitializeListHead,
    (LIST_ENTRY  *ListHead)
    );

  MOCK_FUNCTION_DECLARATION (
    LIST_ENTRY *,
    InsertHeadList,
    (LIST_ENTRY  *ListHead,
     LIST_ENTRY  *Entry)
    );

  MOCK_FUNCTION_DECLARATION (
    LIST_ENTRY *,
    InsertTailList,
    (LIST_ENTRY  *ListHead,
     LIST_ENTRY  *Entry)
    );

  MOCK_FUNCTION_DECLARATION (
    LIST_ENTRY *,
    GetFirstNode,
    (CONST LIST_ENTRY  *List)
    );

  MOCK_FUNCTION_DECLARATION (
    LIST_ENTRY *,
    GetNextNode,
    (CONST LIST_ENTRY  *List,
     CONST LIST_ENTRY  *Node)
    );

  MOCK_FUNCTION_DECLARATION (
    LIST_ENTRY *,
    GetPreviousNode,
    (CONST LIST_ENTRY  *List,
     CONST LIST_ENTRY  *Node)
    );

  MOCK_FUNCTION_DECLARATION (
    BOOLEAN,
    IsListEmpty,
    (CONST LIST_ENTRY  *ListHead)
    );

  MOCK_FUNCTION_DECLARATION (
    BOOLEAN,
    IsNull,
    (CONST LIST_ENTRY  *List,
     CONST LIST_ENTRY  *Node)
    );

  MOCK_FUNCTION_DECLARATION (
    BOOLEAN,
    IsNodeAtEnd,
    (CONST LIST_ENTRY  *List,
     CONST LIST_ENTRY  *Node)
    );

  MOCK_FUNCTION_DECLARATION (
    LIST_ENTRY *,
    SwapListEntries,
    (LIST_ENTRY  *FirstEntry,
     LIST_ENTRY  *SecondEntry)
    );

  MOCK_FUNCTION_DECLARATION (
    LIST_ENTRY *,
    RemoveEntryList,
    (CONST LIST_ENTRY  *Entry)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    QuickSort,
    (VOID  *BufferToSort,
     CONST UINTN  Count,
     CONST UINTN  ElementSize,
     BASE_SORT_COMPARE  CompareFunction,
     VOID  *BufferOneElement)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    LShiftU64,
    (UINT64  Operand,
     UINTN  Count)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    RShiftU64,
    (UINT64  Operand,
     UINTN  Count)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    ARShiftU64,
    (UINT64  Operand,
     UINTN  Count)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    LRotU32,
    (UINT32  Operand,
     UINTN  Count)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    RRotU32,
    (UINT32  Operand,
     UINTN  Count)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    LRotU64,
    (UINT64  Operand,
     UINTN  Count)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    RRotU64,
    (UINT64  Operand,
     UINTN  Count)
    );

  MOCK_FUNCTION_DECLARATION (
    INTN,
    LowBitSet32,
    (UINT32  Operand)
    );

  MOCK_FUNCTION_DECLARATION (
    INTN,
    LowBitSet64,
    (UINT64  Operand)
    );

  MOCK_FUNCTION_DECLARATION (
    INTN,
    HighBitSet32,
    (UINT32  Operand)
    );

  MOCK_FUNCTION_DECLARATION (
    INTN,
    HighBitSet64,
    (UINT64  Operand)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    GetPowerOfTwo32,
    (UINT32  Operand)
    );

  MOCK_FUNCTION_DECLARATION (
    BOOLEAN,
    SevGuestIsEnabled,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    GetPowerOfTwo64,
    (UINT64  Operand)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    SwapBytes16,
    (UINT16  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    SwapBytes32,
    (UINT32  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    SwapBytes64,
    (UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    MultU64x32,
    (UINT64  Multiplicand,
     UINT32  Multiplier)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    MultU64x64,
    (UINT64  Multiplicand,
     UINT64  Multiplier)
    );

  MOCK_FUNCTION_DECLARATION (
    INT64,
    MultS64x64,
    (INT64  Multiplicand,
     INT64  Multiplier)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    DivU64x32,
    (UINT64  Dividend,
     UINT32  Divisor)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    ModU64x32,
    (UINT64  Dividend,
     UINT32  Divisor)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    DivU64x32Remainder,
    (UINT64  Dividend,
     UINT32  Divisor,
     UINT32  *Remainder)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    DivU64x64Remainder,
    (UINT64  Dividend,
     UINT64  Divisor,
     UINT64  *Remainder)
    );

  MOCK_FUNCTION_DECLARATION (
    INT64,
    DivS64x64Remainder,
    (INT64  Dividend,
     INT64  Divisor,
     INT64  *Remainder)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    ReadUnaligned16,
    (CONST VOID  *Buffer)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    WriteUnaligned16,
    (VOID  *Buffer,
     UINT16  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    ReadUnaligned24,
    (CONST VOID  *Buffer)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    WriteUnaligned24,
    (VOID  *Buffer,
     UINT32  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    ReadUnaligned32,
    (CONST VOID  *Buffer)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    WriteUnaligned32,
    (VOID  *Buffer,
     UINT32  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    ReadUnaligned64,
    (CONST VOID  *Buffer)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    WriteUnaligned64,
    (VOID  *Buffer,
     UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT8,
    BitFieldRead8,
    (UINT8  Operand,
     UINTN  StartBit,
     UINTN  EndBit)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT8,
    BitFieldWrite8,
    (UINT8  Operand,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT8  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT8,
    BitFieldOr8,
    (UINT8  Operand,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT8  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT8,
    BitFieldAnd8,
    (UINT8  Operand,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT8  AndData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT8,
    BitFieldAndThenOr8,
    (UINT8  Operand,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT8  AndData,
     UINT8  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    BitFieldRead16,
    (UINT16  Operand,
     UINTN  StartBit,
     UINTN  EndBit)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    BitFieldWrite16,
    (UINT16  Operand,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT16  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    BitFieldOr16,
    (UINT16  Operand,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT16  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    BitFieldAnd16,
    (UINT16  Operand,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT16  AndData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    BitFieldAndThenOr16,
    (UINT16  Operand,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT16  AndData,
     UINT16  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    BitFieldRead32,
    (UINT32  Operand,
     UINTN  StartBit,
     UINTN  EndBit)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    BitFieldWrite32,
    (UINT32  Operand,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT32  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    BitFieldOr32,
    (UINT32  Operand,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT32  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    BitFieldAnd32,
    (UINT32  Operand,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT32  AndData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    BitFieldAndThenOr32,
    (UINT32  Operand,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT32  AndData,
     UINT32  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    BitFieldRead64,
    (UINT64  Operand,
     UINTN  StartBit,
     UINTN  EndBit)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    BitFieldWrite64,
    (UINT64  Operand,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    BitFieldOr64,
    (UINT64  Operand,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT64  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    BitFieldAnd64,
    (UINT64  Operand,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT64  AndData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    BitFieldAndThenOr64,
    (UINT64  Operand,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT64  AndData,
     UINT64  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT8,
    BitFieldCountOnes32,
    (UINT32  Operand,
     UINTN  StartBit,
     UINTN  EndBit)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT8,
    BitFieldCountOnes64,
    (UINT64  Operand,
     UINTN  StartBit,
     UINTN  EndBit)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT8,
    CalculateSum8,
    (CONST UINT8  *Buffer,
     UINTN  Length)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT8,
    CalculateCheckSum8,
    (CONST UINT8  *Buffer,
     UINTN  Length)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    CalculateSum16,
    (CONST UINT16  *Buffer,
     UINTN  Length)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    CalculateCheckSum16,
    (CONST UINT16  *Buffer,
     UINTN  Length)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    CalculateSum32,
    (CONST UINT32  *Buffer,
     UINTN  Length)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    CalculateCheckSum32,
    (CONST UINT32  *Buffer,
     UINTN  Length)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    CalculateSum64,
    (CONST UINT64  *Buffer,
     UINTN  Length)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    CalculateCheckSum64,
    (CONST UINT64  *Buffer,
     UINTN  Length)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    CalculateCrc32,
    (VOID  *Buffer,
     UINTN  Length)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    CalculateCrc16Ansi,
    (CONST VOID  *Buffer,
     UINTN  Length,
     UINT16  InitialValue)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    CalculateCrc32c,
    (CONST VOID  *Buffer,
     UINTN  Length,
     UINT32  InitialValue)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    MemoryFence,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    SetJump,
    (BASE_LIBRARY_JUMP_BUFFER  *JumpBuffer)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    LongJump,
    (BASE_LIBRARY_JUMP_BUFFER  *JumpBuffer,
     UINTN  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    EnableInterrupts,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    DisableInterrupts,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    BOOLEAN,
    SaveAndDisableInterrupts,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    EnableDisableInterrupts,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    BOOLEAN,
    GetInterruptState,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    BOOLEAN,
    SetInterruptState,
    (BOOLEAN  InterruptState)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    CpuPause,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    CpuBreakpoint,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    CpuDeadLoop,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    SpeculationBarrier,
    ()
    );
 #if defined (MDE_CPU_IA32)
  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmFxSave,
    (IA32_FX_BUFFER  *Buffer)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmDisableCache,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmDisablePaging32,
    (SWITCH_STACK_ENTRY_POINT  EntryPoint,
     VOID  *Context1,
     VOID  *Context2,
     VOID  *NewStack)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmReadMm3,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmReadPmc,
    (UINT32  Index)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteCr0,
    (UINTN  Cr0)
    );

  MOCK_FUNCTION_DECLARATION (
    BOOLEAN,
    TdIsEnabled,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadDr2,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadDr3,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadCr2,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmXSetBv,
    (UINT32  Index,
     UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmMsrBitFieldRead32,
    (UINT32  Index,
     UINTN  StartBit,
     UINTN  EndBit)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmReadIdtr,
    (IA32_DESCRIPTOR  *Idtr)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteMm3,
    (UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    AsmReadLdtr,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    AsmReadGs,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmReadMm6,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmEnableCache,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmReadMm0,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmReadMm1,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmInvd,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmLfence,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmMsrOr64,
    (UINT32  Index,
     UINT64  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmPrepareThunk16,
    (THUNK_CONTEXT  *ThunkContext)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmWriteMsr64,
    (UINT32  Index,
     UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmReadMsr64,
    (UINT32  Index)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmWriteMsr32,
    (UINT32  Index,
     UINT32  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmMsrBitFieldWrite64,
    (UINT32  Index,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    BOOLEAN,
    AsmRdRand32,
    (UINT32  *Rand)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmMsrBitFieldAndThenOr32,
    (UINT32  Index,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT32  AndData,
     UINT32  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmReadTsc,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteCr3,
    (UINTN  Cr3)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmMsrBitFieldAndThenOr64,
    (UINT32  Index,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT64  AndData,
     UINT64  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmFxRestore,
    (CONST IA32_FX_BUFFER  *Buffer)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmMwait,
    (UINTN  Eax,
     UINTN  Ecx)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteMm6,
    (UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadCr3,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmDisablePaging64,
    (UINT16  Cs,
     UINT32  EntryPoint,
     UINT32  Context1,
     UINT32  Context2,
     UINT32  NewStack)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    AsmReadFs,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmCpuid,
    (UINT32  Index,
     UINT32  *Eax,
     UINT32  *Ebx,
     UINT32  *Ecx,
     UINT32  *Edx)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmReadMsr32,
    (UINT32  Index)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmEnablePaging64,
    (UINT16  Cs,
     UINT64  EntryPoint,
     UINT64  Context1,
     UINT64  Context2,
     UINT64  NewStack)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteDr7,
    (UINTN  Dr7)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteMm1,
    (UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmMsrBitFieldOr32,
    (UINT32  Index,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT32  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteMm5,
    (UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmCpuidEx,
    (UINT32  Index,
     UINT32  SubIndex,
     UINT32  *Eax,
     UINT32  *Ebx,
     UINT32  *Ecx,
     UINT32  *Edx)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmVmgExit,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmMsrBitFieldOr64,
    (UINT32  Index,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT64  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmPrepareAndThunk16,
    (THUNK_CONTEXT  *ThunkContext)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmEnablePaging32,
    (SWITCH_STACK_ENTRY_POINT  EntryPoint,
     VOID  *Context1,
     VOID  *Context2,
     VOID  *NewStack)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmThunk16,
    (THUNK_CONTEXT  *ThunkContext)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmMsrBitFieldAnd32,
    (UINT32  Index,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT32  AndData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmMsrBitFieldAnd64,
    (UINT32  Index,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT64  AndData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmReadMm4,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteDr4,
    (UINTN  Dr4)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteDr6,
    (UINTN  Dr6)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadDr5,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadDr6,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteDr5,
    (UINTN  Dr5)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    TdVmCall,
    (UINT64  Leaf,
     UINT64  Arg1,
     UINT64  Arg2,
     UINT64  Arg3,
     UINT64  Arg4,
     VOID  *Results)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmReadGdtr,
    (IA32_DESCRIPTOR  *Gdtr)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmMonitor,
    (UINTN  Eax,
     UINTN  Ecx,
     UINTN  Edx)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID *,
    AsmFlushCacheLine,
    (VOID  *LinearAddress)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteDr0,
    (UINTN  Dr0)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    AsmReadSs,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteGdtr,
    (CONST IA32_DESCRIPTOR  *Gdtr)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    AsmReadCs,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmMsrAndThenOr64,
    (UINT32  Index,
     UINT64  AndData,
     UINT64  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmMsrAndThenOr32,
    (UINT32  Index,
     UINT32  AndData,
     UINT32  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmMsrBitFieldWrite32,
    (UINT32  Index,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT32  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadDr0,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteTr,
    (UINT16  Selector)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmGetThunk16Properties,
    (UINT32  *RealModeBufferSize,
     UINT32  *ExtraStackSize)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmReadMm2,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteMm7,
    (UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteDr3,
    (UINTN  Dr3)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadDr4,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteDr2,
    (UINTN  Dr2)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmReadMm7,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteMm0,
    (UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmMsrAnd64,
    (UINT32  Index,
     UINT64  AndData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadDr7,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteMm2,
    (UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWbinvd,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    BOOLEAN,
    AsmRdRand16,
    (UINT16  *Rand)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteMm4,
    (UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmMsrOr32,
    (UINT32  Index,
     UINT32  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmXGetBv,
    (UINT32  Index)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteCr2,
    (UINTN  Cr2)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadCr4,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadEflags,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    TdCall,
    (UINT64  Leaf,
     UINT64  Arg1,
     UINT64  Arg2,
     UINT64  Arg3,
     VOID  *Results)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    AsmReadDs,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    BOOLEAN,
    AsmRdRand64,
    (UINT64  *Rand)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteCr4,
    (UINTN  Cr4)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    AsmReadEs,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    AsmReadTr,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadCr0,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmReadMm5,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmMsrAnd32,
    (UINT32  Index,
     UINT32  AndData)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteIdtr,
    (CONST IA32_DESCRIPTOR  *Idtr)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmMsrBitFieldRead64,
    (UINT32  Index,
     UINTN  StartBit,
     UINTN  EndBit)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteLdtr,
    (UINT16  Ldtr)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadDr1,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteDr1,
    (UINTN  Dr1)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    PatchInstructionX86,
    (X86_ASSEMBLY_PATCH_LABEL  *InstructionEnd,
     UINT64  PatchValue,
     UINTN  ValueSize)
    );
 #endif // defined (MDE_CPU_IA32)
 #if defined (MDE_CPU_X64)
  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmFxSave,
    (IA32_FX_BUFFER  *Buffer)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmPvalidate,
    (PVALIDATE_PAGE_SIZE  PageSize,
     BOOLEAN  Validate,
     PHYSICAL_ADDRESS  Address)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmDisableCache,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmDisablePaging32,
    (SWITCH_STACK_ENTRY_POINT  EntryPoint,
     VOID  *Context1,
     VOID  *Context2,
     VOID  *NewStack)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmReadMm3,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmReadPmc,
    (UINT32  Index)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteCr0,
    (UINTN  Cr0)
    );

  MOCK_FUNCTION_DECLARATION (
    BOOLEAN,
    TdIsEnabled,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadDr2,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadDr3,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadCr2,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmXSetBv,
    (UINT32  Index,
     UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmMsrBitFieldRead32,
    (UINT32  Index,
     UINTN  StartBit,
     UINTN  EndBit)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmReadIdtr,
    (IA32_DESCRIPTOR  *Idtr)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteMm3,
    (UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    AsmReadLdtr,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    AsmReadGs,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmReadMm6,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmEnableCache,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmReadMm0,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmReadMm1,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmInvd,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmLfence,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmMsrOr64,
    (UINT32  Index,
     UINT64  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmPrepareThunk16,
    (THUNK_CONTEXT  *ThunkContext)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmWriteMsr64,
    (UINT32  Index,
     UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmReadMsr64,
    (UINT32  Index)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmWriteMsr32,
    (UINT32  Index,
     UINT32  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmMsrBitFieldWrite64,
    (UINT32  Index,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    BOOLEAN,
    AsmRdRand32,
    (UINT32  *Rand)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmMsrBitFieldAndThenOr32,
    (UINT32  Index,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT32  AndData,
     UINT32  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmReadTsc,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteCr3,
    (UINTN  Cr3)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmMsrBitFieldAndThenOr64,
    (UINT32  Index,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT64  AndData,
     UINT64  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmFxRestore,
    (CONST IA32_FX_BUFFER  *Buffer)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmMwait,
    (UINTN  Eax,
     UINTN  Ecx)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteMm6,
    (UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadCr3,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmDisablePaging64,
    (UINT16  Cs,
     UINT32  EntryPoint,
     UINT32  Context1,
     UINT32  Context2,
     UINT32  NewStack)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    AsmReadFs,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmCpuid,
    (UINT32  Index,
     UINT32  *Eax,
     UINT32  *Ebx,
     UINT32  *Ecx,
     UINT32  *Edx)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmReadMsr32,
    (UINT32  Index)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmEnablePaging64,
    (UINT16  Cs,
     UINT64  EntryPoint,
     UINT64  Context1,
     UINT64  Context2,
     UINT64  NewStack)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteDr7,
    (UINTN  Dr7)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteMm1,
    (UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmMsrBitFieldOr32,
    (UINT32  Index,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT32  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteMm5,
    (UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmCpuidEx,
    (UINT32  Index,
     UINT32  SubIndex,
     UINT32  *Eax,
     UINT32  *Ebx,
     UINT32  *Ecx,
     UINT32  *Edx)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmVmgExit,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmMsrBitFieldOr64,
    (UINT32  Index,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT64  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmPrepareAndThunk16,
    (THUNK_CONTEXT  *ThunkContext)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmEnablePaging32,
    (SWITCH_STACK_ENTRY_POINT  EntryPoint,
     VOID  *Context1,
     VOID  *Context2,
     VOID  *NewStack)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmThunk16,
    (THUNK_CONTEXT  *ThunkContext)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmMsrBitFieldAnd32,
    (UINT32  Index,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT32  AndData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmRmpAdjust,
    (UINT64  Rax,
     UINT64  Rcx,
     UINT64  Rdx)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmMsrBitFieldAnd64,
    (UINT32  Index,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT64  AndData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmReadMm4,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteDr4,
    (UINTN  Dr4)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteDr6,
    (UINTN  Dr6)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadDr5,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadDr6,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteDr5,
    (UINTN  Dr5)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    TdVmCall,
    (UINT64  Leaf,
     UINT64  Arg1,
     UINT64  Arg2,
     UINT64  Arg3,
     UINT64  Arg4,
     VOID  *Results)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmReadGdtr,
    (IA32_DESCRIPTOR  *Gdtr)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmMonitor,
    (UINTN  Eax,
     UINTN  Ecx,
     UINTN  Edx)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID *,
    AsmFlushCacheLine,
    (VOID  *LinearAddress)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteDr0,
    (UINTN  Dr0)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    AsmReadSs,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteGdtr,
    (CONST IA32_DESCRIPTOR  *Gdtr)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    AsmReadCs,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmMsrAndThenOr64,
    (UINT32  Index,
     UINT64  AndData,
     UINT64  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmMsrAndThenOr32,
    (UINT32  Index,
     UINT32  AndData,
     UINT32  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmMsrBitFieldWrite32,
    (UINT32  Index,
     UINTN  StartBit,
     UINTN  EndBit,
     UINT32  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadDr0,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteTr,
    (UINT16  Selector)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmGetThunk16Properties,
    (UINT32  *RealModeBufferSize,
     UINT32  *ExtraStackSize)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmReadMm2,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteMm7,
    (UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteDr3,
    (UINTN  Dr3)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadDr4,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteDr2,
    (UINTN  Dr2)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmReadMm7,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteMm0,
    (UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmMsrAnd64,
    (UINT32  Index,
     UINT64  AndData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadDr7,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteMm2,
    (UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWbinvd,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    BOOLEAN,
    AsmRdRand16,
    (UINT16  *Rand)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteMm4,
    (UINT64  Value)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmMsrOr32,
    (UINT32  Index,
     UINT32  OrData)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmXGetBv,
    (UINT32  Index)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteCr2,
    (UINTN  Cr2)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadCr4,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadEflags,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    TdCall,
    (UINT64  Leaf,
     UINT64  Arg1,
     UINT64  Arg2,
     UINT64  Arg3,
     VOID  *Results)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    AsmReadDs,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    BOOLEAN,
    AsmRdRand64,
    (UINT64  *Rand)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteCr4,
    (UINTN  Cr4)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    AsmReadEs,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT16,
    AsmReadTr,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadCr0,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmReadMm5,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT32,
    AsmMsrAnd32,
    (UINT32  Index,
     UINT32  AndData)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteIdtr,
    (CONST IA32_DESCRIPTOR  *Idtr)
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    AsmMsrBitFieldRead64,
    (UINT32  Index,
     UINTN  StartBit,
     UINTN  EndBit)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    AsmWriteLdtr,
    (UINT16  Ldtr)
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmReadDr1,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINTN,
    AsmWriteDr1,
    (UINTN  Dr1)
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    PatchInstructionX86,
    (X86_ASSEMBLY_PATCH_LABEL  *InstructionEnd,
     UINT64  PatchValue,
     UINTN  ValueSize)
    );
 #endif // defined (MDE_CPU_X64)
 #if defined (MDE_CPU_RISCV64)
  MOCK_FUNCTION_DECLARATION (
    UINT64,
    RiscVGetSupervisorScratch,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    RiscVGetSupervisorStvec,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    RiscVSetSupervisorStvec,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    RiscVDisableTimerInterrupt,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    RiscVReadTimer,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    RiscVEnableTimerInterrupt,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    RiscVClearPendingTimerInterrupt,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    RiscVSetSupervisorScratch,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    VOID,
    RiscVSetSupervisorAddressTranslationRegister,
    ()
    );

  MOCK_FUNCTION_DECLARATION (
    UINT64,
    RiscVGetSupervisorTrapCause,
    ()
    );
 #endif // defined (MDE_CPU_RISCV64)
};

#endif
