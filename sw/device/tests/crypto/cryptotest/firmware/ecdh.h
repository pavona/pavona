// Copyright lowRISC contributors (OpenTitan project).
// Copyright zeroRISC Inc.
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

#ifndef OPENTITAN_SW_DEVICE_TESTS_CRYPTO_CRYPTOTEST_FIRMWARE_ECDH_H_
#define OPENTITAN_SW_DEVICE_TESTS_CRYPTO_CRYPTOTEST_FIRMWARE_ECDH_H_

#include "sw/device/lib/base/status.h"
#include "sw/device/lib/crypto/impl/ecc/p256.h"
#include "sw/device/lib/crypto/impl/ecc/p384.h"
#include "sw/device/lib/ujson/ujson.h"
#include "sw/device/tests/crypto/cryptotest/json/ecdh_commands.h"

enum {
  /**
   * Bytes in one share of an ECDH/P-256 shared secret.
   */
  kP256SharedSecretBytes = 32,
  /**
   * Bytes in one share of an ECDH/P-384 shared secret.
   */
  kP384SharedSecretBytes = 48,
  /**
   * Words in one share of an ECDH/P-256 shared secret.
   */
  kP256SharedSecretWords = kP256SharedSecretBytes / sizeof(uint32_t),
  /**
   * Words in one share of an ECDH/P-384 shared secret.
   */
  kP384SharedSecretWords = kP384SharedSecretBytes / sizeof(uint32_t),
};

// Scratch memory for ECDH tests.
typedef struct ecdh_test_scratch {
  union {
    p256_point_t p256;
    p384_point_t p384;
  } pk;
  union {
    p256_masked_scalar_t p256;
    p384_masked_scalar_t p384;
  } sk;
  union {
    p256_point_t p256;
    p384_point_t p384;
  } peer_pk;
  uint32_t ss[kP384SharedSecretWords * 2];
  union {
    cryptotest_ecdh_keygen_derive_output_t keygen_derive_out;
    cryptotest_ecdh_derive_output_t derive_out;
  } work;
} ecdh_test_scratch_t;

status_t handle_ecdh(ujson_t *uj, ecdh_test_scratch_t *s);

#endif  // OPENTITAN_SW_DEVICE_TESTS_CRYPTO_CRYPTOTEST_FIRMWARE_ECDH_H_
