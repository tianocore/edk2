/** @file
  Manageability IPMI Helper Library

  Copyright (C) 2023-2026 Advanced Micro Devices, Inc. All rights reserved.<BR>
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Uefi.h>
#include <Library/DebugLib.h>
#include <Library/ManageabilityTransportIpmiLib.h>

#include <IndustryStandard/Ipmi.h>

//
// BaseManageabilityTransportHelper is used by PEI, DXE and SMM.
// Make sure the global variables added here should be unchangeable.
//
MANAGEABILITY_IPMI_COMPLETTION_CODE_MAPPING  IpmiCompletionCodeMapping[] = {
  { IPMI_COMP_CODE_NORMAL,                          L"IPMI Completion Code - Normal",                                    MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_NO_ERRORS       },
  { IPMI_COMP_CODE_NODE_BUSY,                       L"IPMI Completion Code - Busy",                                      MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_BUSY_IN_READ    },
  { IPMI_COMP_CODE_INVALID_COMMAND,                 L"IPMI Completion Code - Invalid command",                           MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_INVALID_COMMAND },
  { IPMI_COMP_CODE_INVALID_FOR_GIVEN_LUN,           L"IPMI Completion Code - Invalid command for given LUN",             MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_INVALID_COMMAND },
  { IPMI_COMP_CODE_TIMEOUT,                         L"IPMI Completion Code - Timeout",                                   MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_ERROR           },
  { IPMI_COMP_CODE_OUT_OF_SPACE,                    L"IPMI Completion Code - Out of space",                              MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_ERROR           },
  { IPMI_COMP_CODE_RESERVATION_CANCELED_OR_INVALID, L"IPMI Completion Code - Reservation canceled or invalid",           MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_ERROR           },
  { IPMI_COMP_CODE_REQUEST_DATA_TRUNCATED,          L"IPMI Completion Code - Request data truncated",                    MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_ERROR           },
  { IPMI_COMP_CODE_INVALID_REQUEST_DATA_LENGTH,     L"IPMI Completion Code - Invalid request data length",               MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_ERROR           },
  { IPMI_COMP_CODE_REQUEST_EXCEED_LIMIT,            L"IPMI Completion Code - Request data field length limit exceeded",  MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_ERROR           },
  { IPMI_COMP_CODE_OUT_OF_RANGE,                    L"IPMI Completion Code - Parameter out of range",                    MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_ERROR           },
  { IPMI_COMP_CODE_CANNOT_RETURN,                   L"IPMI Completion Code - Cannot return requested bytes",             MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_ERROR           },
  { IPMI_COMP_CODE_NOT_PRESENT,                     L"IPMI Completion Code - Requested item not present",                MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_ERROR           },
  { IPMI_COMP_CODE_INVALID_DATA_FIELD,              L"IPMI Completion Code - Invalid request data field",                MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_ERROR           },
  { IPMI_COMP_CODE_COMMAND_ILLEGAL,                 L"IPMI Completion Code - Command illegal for sensor or record type", MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_ERROR           },
  { IPMI_COMP_CODE_CMD_RESP_NOT_PROVIDED,           L"IPMI Completion Code - Response could not be provided",            MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_ERROR           },
  { IPMI_COMP_CODE_FAIL_DUP_REQUEST,                L"IPMI Completion Code - Duplicate request",                         MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_ERROR           },
  { IPMI_COMP_CODE_SDR_REP_IN_UPDATE_MODE,          L"IPMI Completion Code - SDR repository in update mode",             MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_ERROR           },
  { IPMI_COMP_CODE_DEV_IN_FW_UPDATE_MODE,           L"IPMI Completion Code - Device in firmware update mode",            MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_ERROR           },
  { IPMI_COMP_CODE_BMC_INIT_IN_PROGRESS,            L"IPMI Completion Code - BMC initialization in progress",            MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_ERROR           },
  { IPMI_COMP_CODE_DEST_UNAVAILABLE,                L"IPMI Completion Code - Destination unavailable",                   MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_ERROR           },
  { IPMI_COMP_CODE_INSUFFICIENT_PRIVILEGE,          L"IPMI Completion Code - Insufficient privilege",                    MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_ERROR           },
  { IPMI_COMP_CODE_UNSUPPORTED_IN_PRESENT_STATE,    L"IPMI Completion Code - Command not supported in present state",    MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_ERROR           },
  { IPMI_COMP_CODE_SUBFUNCTION_DISABLED,            L"IPMI Completion Code - Subfunction disabled",                      MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_ERROR           },
  { IPMI_COMP_CODE_UNSPECIFIED,                     L"IPMI Completion Code - Unspecified error",                         MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS_ERROR           }
};

UINT8  IpmiCompletionCodeMappingEntries = sizeof (IpmiCompletionCodeMapping) / sizeof (MANAGEABILITY_IPMI_COMPLETTION_CODE_MAPPING);

///
/// IPMI Helper Functions.
///

/**
  This function returns a human readable string of IPMI KCS Completion Code
  and returns the corresponding additional status of transport interface.

  Only standard generic codes (00, C0-D6 and FF) are mapped. EFI_SUCCESS means
  the code is recognized, not that the IPMI command succeeded.

  @param [in]  CompletionCode     The Completion Code returned from KCS.
  @param [out] CompletionCodeStr  Human readable string of IPMI Completion Code.
  @param [out] AdditionalStatus   Return the additional status.

  @retval  EFI_SUCCESS            The information of Completion Code is returned.
  @retval  EFI_NOT_FOUND          No information of Completion Code is returned.
  @retval  EFI_INVALID_PARAMETER  The given parameter is incorrect.

**/
EFI_STATUS
EFIAPI
IpmiHelperCheckCompletionCode (
  IN   UINT8                                      CompletionCode,
  OUT  CHAR16                                     **CompletionCodeStr,
  OUT  MANAGEABILITY_TRANSPORT_ADDITIONAL_STATUS  *AdditionalStatus
  )
{
  UINT8                                        Index;
  MANAGEABILITY_IPMI_COMPLETTION_CODE_MAPPING  *ThisCcMapping;

  if ((CompletionCodeStr == NULL) || (AdditionalStatus == NULL)) {
    return EFI_INVALID_PARAMETER;
  }

  *AdditionalStatus = 0;
  ThisCcMapping     = IpmiCompletionCodeMapping;
  for (Index = 0; Index < IpmiCompletionCodeMappingEntries; Index++) {
    if (ThisCcMapping->CompletionCode == CompletionCode) {
      *CompletionCodeStr = ThisCcMapping->CompletionCodeString;
      *AdditionalStatus  = ThisCcMapping->AdditionalStatus;
      return EFI_SUCCESS;
    }

    ThisCcMapping++;
  }

  return EFI_NOT_FOUND;
}
