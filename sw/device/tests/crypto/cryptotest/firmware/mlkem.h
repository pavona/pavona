// Copyright zeroRISC Inc.
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

#ifndef OPENTITAN_SW_DEVICE_TESTS_CRYPTO_CRYPTOTEST_FIRMWARE_MLKEM_H_
#define OPENTITAN_SW_DEVICE_TESTS_CRYPTO_CRYPTOTEST_FIRMWARE_MLKEM_H_

#include "sw/device/lib/base/macros.h"
#include "sw/device/lib/base/status.h"
#include "sw/device/lib/crypto/include/mlkem.h"
#include "sw/device/lib/ujson/ujson.h"
#include "sw/device/tests/crypto/cryptotest/json/mlkem_commands.h"

// Scratch memory for ML-KEM tests.
typedef struct mlkem_test_scratch {
  uint32_t pk[OT_CEIL_DIV(MLKEM_CMD_MAX_EK_BYTES, sizeof(uint32_t))];
  uint32_t sk[2 * OT_CEIL_DIV(MLKEM_CMD_MAX_DK_BYTES, sizeof(uint32_t))];
  uint32_t ct[OT_CEIL_DIV(MLKEM_CMD_MAX_CT_BYTES, sizeof(uint32_t))];
  // Crypto work area, dk import scratch, and response staging: the response
  // is only assembled once the crypto has finished.
  union {
    uint32_t keypair[kOtcryptoMlkem1024WorkBufferKeypairWords];
    uint32_t encaps[kOtcryptoMlkem1024WorkBufferEncapsWords];
    uint32_t decaps[kOtcryptoMlkem1024WorkBufferDecapsWords];
    uint32_t
        dk_scratch[2 * OT_CEIL_DIV(MLKEM_CMD_MAX_DK_BYTES, sizeof(uint32_t))];
    cryptotest_mlkem_keygen_decaps_output_t keygen_decaps_out;
    cryptotest_mlkem_keygen_output_t keygen_out;
    cryptotest_mlkem_encaps_output_t encaps_out;
  } work;
} mlkem_test_scratch_t;

status_t handle_mlkem(ujson_t *uj, mlkem_test_scratch_t *s);

#endif  // OPENTITAN_SW_DEVICE_TESTS_CRYPTO_CRYPTOTEST_FIRMWARE_MLKEM_H_
