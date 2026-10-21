// Copyright lowRISC contributors (OpenTitan project).
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

#include "sw/device/lib/arch/boot_stage.h"
#include "sw/device/lib/base/macros.h"
#include "sw/device/lib/crypto/drivers/entropy.h"
#include "sw/device/lib/crypto/include/key_transport.h"
#include "sw/device/lib/dif/dif_keymgr_dpe.h"
#include "sw/device/lib/dif/dif_kmac.h"
#include "sw/device/lib/runtime/log.h"
#include "sw/device/lib/testing/keymgr_dpe_testutils.h"
#include "sw/device/lib/testing/test_framework/check.h"
#include "sw/device/lib/testing/test_framework/ottf_main.h"

// Module ID for status codes.
#define MODULE_ID MAKE_MODULE_ID('t', 's', 't')

// Key version data for testing.
static const uint32_t kKeyVersion = 0x0;

// Key salt for testing.
static const uint32_t kKeySalt[7] = {
    0x00112233, 0x44556677, 0x8899aabb, 0xccddeeff,
    0x00010203, 0x04050607, 0x08090a0b,
};

// Key configuration for wrapping key (AES-256).
static const otcrypto_key_config_t kWrappingKeyConfig = {
    .version = kOtcryptoLibVersion1,
    .key_mode = kOtcryptoKeyModeAesKwp,
    .key_length = 256 / 8,
    .hw_backed = kHardenedBoolTrue,
    .security_level = kOtcryptoKeySecurityLevelPassiveRemote,
};

/**
 * Check that wrapping and unwrapping returns the original key.
 *
 * @param key_to_wrap Blinded key to wrap/unwrap.
 * @param kek_kek AES-KWP key to wrap with.
 */
static status_t run_wrap_unwrap(const otcrypto_blinded_key_t *key_to_wrap,
                                const otcrypto_blinded_key_t *key_kek) {
  size_t wrapped_num_words;
  TRY(otcrypto_wrapped_key_len(key_to_wrap->config, &wrapped_num_words));

  // Wrap the key.
  uint32_t wrapped_key_data[wrapped_num_words];
  otcrypto_word32_buf_t wrapped_key = {
      .data = wrapped_key_data,
      .len = ARRAYSIZE(wrapped_key_data),
  };
  TRY(otcrypto_key_wrap(key_to_wrap, key_kek, wrapped_key));

  // Unwrap the key.
  hardened_bool_t success;
  TRY_CHECK(key_to_wrap->keyblob_length % sizeof(uint32_t) == 0);
  size_t keyblob_words = key_to_wrap->keyblob_length / sizeof(uint32_t);
  uint32_t unwrapped_key_keyblob[keyblob_words];
  otcrypto_blinded_key_t unwrapped_key = {
      .keyblob_length = keyblob_words * sizeof(uint32_t),
      .keyblob = unwrapped_key_keyblob,
  };
  uint32_t work[ARRAYSIZE(wrapped_key_data)];
  TRY(otcrypto_key_unwrap(
      (otcrypto_const_word32_buf_t){
          .data = wrapped_key_data,
          .len = ARRAYSIZE(wrapped_key_data),
      },
      key_kek, &success, &unwrapped_key,
      (otcrypto_word32_buf_t){.data = work, .len = ARRAYSIZE(work)}));

  // Check the result.
  TRY_CHECK(success == kHardenedBoolTrue);
  TRY_CHECK_ARRAYS_EQ(unwrapped_key.keyblob, key_to_wrap->keyblob,
                      keyblob_words);
  TRY_CHECK(memcmp(&unwrapped_key.config, &key_to_wrap->config,
                   sizeof(otcrypto_key_config_t)) == 0);
  TRY_CHECK(unwrapped_key.keyblob_length == key_to_wrap->keyblob_length);
  TRY_CHECK(unwrapped_key.checksum == key_to_wrap->checksum);

  return OK_STATUS();
}

/**
 * Test wrapping/unwrapping a random key.
 */
static status_t wrap_unwrap_random_test(void) {
  const otcrypto_key_config_t kKmacKeyConfig = {
      .version = kOtcryptoLibVersion1,
      .key_mode = kOtcryptoKeyModeKmac128,
      .key_length = 128 / 8,
      .hw_backed = kHardenedBoolFalse,
      .security_level = kOtcryptoKeySecurityLevelPassiveRemote,
  };

  // Generate a random KMAC key.
  uint32_t keyblob[(kKmacKeyConfig.key_length * 2) / sizeof(uint32_t)];
  otcrypto_blinded_key_t kmac_key = {
      .config = kKmacKeyConfig,
      .keyblob_length = sizeof(keyblob),
      .keyblob = keyblob,
  };
  otcrypto_const_byte_buf_t personalization = {.data = NULL, .len = 0};
  TRY(otcrypto_symmetric_keygen(personalization, &kmac_key));

  // Construct the sideloaded wrapping key.
  uint32_t
      keyblob_kek[(sizeof(kKeyVersion) + sizeof(kKeySalt)) / sizeof(uint32_t)];
  otcrypto_blinded_key_t kek = {
      .config = kWrappingKeyConfig,
      .keyblob_length = sizeof(keyblob_kek),
      .keyblob = keyblob_kek,
  };
  otcrypto_const_word32_buf_t key_salt_buf = {
      .data = kKeySalt,
      .len = sizeof(kKeySalt) / sizeof(uint32_t),
  };
  TRY(otcrypto_hw_backed_key(kKeyVersion, key_salt_buf, &kek));

  return run_wrap_unwrap(&kmac_key, &kek);
}

/**
 * Setup keymgr and entropy complex.
 *
 * Run this before any tests.
 */
static status_t test_setup(void) {
  // Initialize the key manager and advance to OwnerRootKey state.  Note: the
  // keymgr testutils set this up using software entropy, so there is no need
  // to initialize the entropy complex first. However, this is of course not
  // the expected setup in production.
  dif_keymgr_dpe_t keymgr_dpe;
  TRY(keymgr_dpe_testutils_startup(&keymgr_dpe, kDifKeymgrDpeSlot0));

  if (kBootStage == kBootStageRom || kBootStage == kBootStageRomExt) {
    TRY(keymgr_dpe_testutils_advance_state(&keymgr_dpe, &kCreatorParams));
    TRY(keymgr_dpe_testutils_advance_state(&keymgr_dpe, &kOwnerIntParams));
  } else if (kBootStage == kBootStageOwner) {
    TRY(keymgr_dpe_testutils_advance_state(&keymgr_dpe, &kOwnerRootKeyParams));
  }

  TRY(keymgr_dpe_testutils_check_state(&keymgr_dpe,
                                       kDifKeymgrDpeStateAvailable));

  // Initialize entropy complex for cryptolib, which the key manager uses to
  // clear sideloaded keys. The `keymgr_dpe_testutils_startup` function restarts
  // the device, so this should happen afterwards.
  return entropy_complex_init();
}

OTTF_DEFINE_TEST_CONFIG();

bool test_main(void) {
  status_t result = OK_STATUS();

  CHECK_STATUS_OK(test_setup());
  EXECUTE_TEST(result, wrap_unwrap_random_test);

  return status_ok(result);
}
