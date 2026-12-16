/** @file
  Key Context structure for EdDsa, ML-DSA and SLH-DSA API
  and ECC Context structure.

  Copyright (c) 2026, Intel Corporation. All rights reserved.
  SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#pragma once

#include <openssl/evp.h>

//
// Key Context for EdDsa, ML-DSA and SLH-DSA.
//
typedef struct {
  INT32       Nid;
  EVP_PKEY    *EvpPkey;
} KEY_CONTEXT;

//
// Key Context for EC.
//
typedef struct {
  EVP_PKEY    *EvpPkey;
  EVP_PKEY    *EvpParam;
} EC_CONTEXT;
