//
// Copyright (c) Microsoft Corporation.
// SPDX-License-Identifier: BSD-2-Clause-Patent
//

  .pushsection .note.gnu.property, "a", %note
  .balign 8
  .long 4                         // Name size
  .long 16                        // Descriptor size
  .long 5                         // NT_GNU_PROPERTY_TYPE_0
  .asciz "GNU"
  .long 0xc0000000                // GNU_PROPERTY_AARCH64_FEATURE_1_AND
  .long 4
  .long 1                         // GNU_PROPERTY_AARCH64_FEATURE_1_BTI
  .long 0
  .popsection
