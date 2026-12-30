// Copyright zeroRISC Inc.
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

#ifndef OPENTITAN_SW_DEVICE_TESTS_CRYPTO_CRYPTOTEST_FIRMWARE_MLDSA_H_
#define OPENTITAN_SW_DEVICE_TESTS_CRYPTO_CRYPTOTEST_FIRMWARE_MLDSA_H_

#include "sw/device/lib/base/macros.h"
#include "sw/device/lib/base/status.h"
#include "sw/device/lib/crypto/include/mldsa.h"
#include "sw/device/lib/ujson/ujson.h"
#include "sw/device/tests/crypto/cryptotest/json/mldsa_commands.h"

// Scratch memory for ML-DSA tests.
typedef struct mldsa_test_scratch {
  uint32_t sk[2 * OT_CEIL_DIV(MLDSA_CMD_MAX_SK_BYTES, sizeof(uint32_t))];
  uint32_t pk[OT_CEIL_DIV(MLDSA_CMD_MAX_PK_BYTES, sizeof(uint32_t))];
  uint32_t sig[OT_CEIL_DIV(MLDSA_CMD_MAX_SIG_BYTES, sizeof(uint32_t))];
  union {
    cryptotest_mldsa_keygen_data_t keygen;
    cryptotest_mldsa_keygen_sign_data_t keygen_sign;
    cryptotest_mldsa_siggen_data_t siggen;
    cryptotest_mldsa_sigver_data_t sigver;
  } cmd;
  // Crypto work area, sk import scratch, and response staging: the response
  // is only assembled once the crypto has finished.
  union {
    uint32_t keypair[kOtcryptoMldsa87WorkBufferKeypairWords];
    uint32_t sign[kOtcryptoMldsa87WorkBufferSignWords];
    uint32_t verify[kOtcryptoMldsa87WorkBufferVerifyWords];
    uint32_t
        sk_scratch[2 * OT_CEIL_DIV(MLDSA_CMD_MAX_SK_BYTES, sizeof(uint32_t))];
    cryptotest_mldsa_keygen_output_t keygen_out;
    cryptotest_mldsa_keygen_sign_output_t keygen_sign_out;
    cryptotest_mldsa_siggen_output_t siggen_out;
  } work;
} mldsa_test_scratch_t;

status_t handle_mldsa(ujson_t *uj, mldsa_test_scratch_t *s);

#endif  // OPENTITAN_SW_DEVICE_TESTS_CRYPTO_CRYPTOTEST_FIRMWARE_MLDSA_H_
