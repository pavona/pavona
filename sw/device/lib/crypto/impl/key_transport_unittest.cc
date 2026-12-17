// Copyright lowRISC contributors (OpenTitan project).
// Copyright zeroRISC Inc.
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

#include "sw/device/lib/crypto/include/key_transport.h"

#include <array>

#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "hw/top/dt/aes.h"
#include "sw/device/lib/base/mock_abs_mmio.h"
#include "sw/device/lib/crypto/impl/integrity.h"
#include "sw/device/lib/crypto/impl/keyblob.h"
#include "sw/device/lib/crypto/impl/status.h"
#include "sw/device/lib/crypto/include/datatypes.h"

#include "hw/top/aes_regs.h"  // Generated.

namespace key_transport_unittest {
namespace {
using ::testing::ElementsAreArray;

#define EXPECT_OK(status_) EXPECT_EQ(status_.value, OTCRYPTO_OK.value)
#define EXPECT_NOT_OK(status_) EXPECT_NE(status_.value, OTCRYPTO_OK.value)

// Key configuration for testing (128-bit AES-CTR hardware-backed key).
constexpr otcrypto_key_config_t kConfigHwBackedAesCtr128 = {
    .version = kOtcryptoLibVersion1,
    .key_mode = kOtcryptoKeyModeAesCtr,
    .key_length = 128 / 8,
    .hw_backed = kHardenedBoolTrue,
    .exportable = kHardenedBoolFalse,
    .cdi = kOtcryptoKeyCdiSealing,
    .security_level = kOtcryptoKeySecurityLevelPassiveRemote,
};

// Invalid RSA key configuration for testing (sideloaded RSA-2048 key).
constexpr otcrypto_key_config_t kConfigRsaInvalid = {
    .version = kOtcryptoLibVersion1,
    .key_mode = kOtcryptoKeyModeRsaSignPkcs,
    .key_length = 2048 / 8,
    .hw_backed = kHardenedBoolTrue,
    .exportable = kHardenedBoolFalse,
    .cdi = kOtcryptoKeyCdiSealing,
    .security_level = kOtcryptoKeySecurityLevelPassiveRemote,
};

// Key configuration for testing (128-bit AES-CTR exportable key).
constexpr otcrypto_key_config_t kConfigExportableAesCtr128 = {
    .version = kOtcryptoLibVersion1,
    .key_mode = kOtcryptoKeyModeAesCtr,
    .key_length = 128 / 8,
    .hw_backed = kHardenedBoolFalse,
    .exportable = kHardenedBoolTrue,
    .cdi = kOtcryptoKeyCdiSealing,
    .security_level = kOtcryptoKeySecurityLevelPassiveRemote,
};

// Key configuration for testing (128-bit AES-CTR non-exportable key).
constexpr otcrypto_key_config_t kConfigNonExportableAesCtr128 = {
    .version = kOtcryptoLibVersion1,
    .key_mode = kOtcryptoKeyModeAesCtr,
    .key_length = 128 / 8,
    .hw_backed = kHardenedBoolFalse,
    .exportable = kHardenedBoolFalse,
    .cdi = kOtcryptoKeyCdiSealing,
    .security_level = kOtcryptoKeySecurityLevelPassiveRemote,
};

// Key configuration for testing (256-bit AES-KWP key).
constexpr otcrypto_key_config_t kConfigAesKwp256 = {
    .version = kOtcryptoLibVersion1,
    .key_mode = kOtcryptoKeyModeAesKwp,
    .key_length = 256 / 8,
    .hw_backed = kHardenedBoolFalse,
    .exportable = kHardenedBoolFalse,
    .cdi = kOtcryptoKeyCdiSealing,
    .security_level = kOtcryptoKeySecurityLevelPassiveRemote,
};

TEST(KeyTransport, HwBackedKeyToDiversificationData) {
  uint32_t test_version = 0xf0f1f2f3;
  std::array<uint32_t, 7> test_salt = {0x01234567, 0x89abcdef, 0x00010203,
                                       0x04050607, 0x08090a0b, 0x0c0d0e0f,
                                       0x10111213};
  otcrypto_const_word32_buf_t test_salt_buf = {
      .data = test_salt.data(),
      .len = test_salt.size(),
  };

  // Create a key handle from the test data.
  uint32_t keyblob[32] = {0};
  otcrypto_blinded_key_t key = {
      .config = kConfigHwBackedAesCtr128,
      .keyblob_length = 32,
      .keyblob = keyblob,
      .checksum = 0,
  };
  EXPECT_EQ(
      status_ok(otcrypto_hw_backed_key(test_version, test_salt_buf, &key)),
      true);

  // Expect that converting to keymgr diversification data generates the same
  // version and salt.
  keymgr_diversification_t diversification;
  EXPECT_EQ(
      status_ok(keyblob_to_keymgr_diversification(&key, &diversification)),
      true);
  EXPECT_EQ(diversification.version, test_version);
  for (size_t i = 0; i < kKeymgrSaltNumWords - 1; i++) {
    EXPECT_EQ(diversification.salt[i], test_salt[i]);
  }
  EXPECT_EQ(diversification.salt[kKeymgrSaltNumWords - 1],
            kConfigHwBackedAesCtr128.key_mode);
}

TEST(KeyTransport, HwBackedRsaKeyFails) {
  uint32_t test_version = 0xf0f1f2f3;
  std::array<uint32_t, 7> test_salt = {0x01234567, 0x89abcdef, 0x00010203,
                                       0x04050607, 0x08090a0b, 0x0c0d0e0f,
                                       0x10111213};
  otcrypto_const_word32_buf_t test_salt_buf = {
      .data = test_salt.data(),
      .len = test_salt.size(),
  };

  // Create a key handle from the test data.
  uint32_t keyblob[32] = {0};
  otcrypto_blinded_key_t key = {
      .config = kConfigRsaInvalid,
      .keyblob_length = 32,
      .keyblob = keyblob,
      .checksum = 0,
  };

  // Expect the hardware-backed RSA key to be rejected.
  EXPECT_EQ(
      status_ok(otcrypto_hw_backed_key(test_version, test_salt_buf, &key)),
      false);
}

TEST(KeyTransport, BlindedKeyImportExport) {
  std::array<uint32_t, 4> share0 = {0x00010203, 0x04050607, 0x08090a0b,
                                    0x0c0d0e0f};
  std::array<uint32_t, 4> share1 = {0xf0f1f2f3, 0xf4f5f6f7, 0xf8f9fafb,
                                    0xfcfdfeff};

  // Determine the unmasked value of the key.
  std::array<uint32_t, 4> unmasked_key;
  for (size_t i = 0; i < unmasked_key.size(); i++) {
    unmasked_key[i] = share0[i] ^ share1[i];
  }

  uint32_t keyblob[share0.size() * 2];
  otcrypto_blinded_key_t blinded_key = {
      .config = kConfigExportableAesCtr128,
      .keyblob_length = sizeof(keyblob),
      .keyblob = keyblob,
      .checksum = 0,
  };

  // Import the key into the blinded key struct.
  EXPECT_EQ(status_ok(otcrypto_import_blinded_key(
                (otcrypto_const_word32_buf_t){
                    .data = share0.data(),
                    .len = share0.size(),
                },
                (otcrypto_const_word32_buf_t){
                    .data = share1.data(),
                    .len = share1.size(),
                },
                &blinded_key)),
            true);

  // Zero the original inputs (they should now be safe to free).
  memset(share0.data(), 0, sizeof(share0));
  memset(share1.data(), 0, sizeof(share1));

  // Export the key again.
  otcrypto_word32_buf_t share0_buf = {
      .data = share0.data(),
      .len = share0.size(),
  };
  otcrypto_word32_buf_t share1_buf = {
      .data = share1.data(),
      .len = share1.size(),
  };
  EXPECT_EQ(status_ok(otcrypto_export_blinded_key(&blinded_key, share0_buf,
                                                  share1_buf)),
            true);

  // Unmask the result and compare to the unmasked key.
  for (size_t i = 0; i < unmasked_key.size(); i++) {
    EXPECT_EQ(unmasked_key[i], share0[i] ^ share1[i]);
  }
}

TEST(KeyTransport, BlindedKeyImportBadLengths) {
  std::array<uint32_t, 4> share0 = {0x00010203, 0x04050607, 0x08090a0b,
                                    0x0c0d0e0f};
  std::array<uint32_t, 4> share1 = {0xf0f1f2f3, 0xf4f5f6f7, 0xf8f9fafb,
                                    0xfcfdfeff};

  // Create destination struct.
  uint32_t keyblob[share0.size() * 2];
  otcrypto_blinded_key_t blinded_key = {
      .config = kConfigExportableAesCtr128,
      .keyblob_length = sizeof(keyblob),
      .keyblob = keyblob,
      .checksum = 0,
  };

  // Set a bad length for share 0 and expect the import to fail.
  EXPECT_EQ(status_ok(otcrypto_import_blinded_key(
                (otcrypto_const_word32_buf_t){
                    .data = share0.data(),
                    .len = share0.size() - 1,
                },
                (otcrypto_const_word32_buf_t){
                    .data = share1.data(),
                    .len = share1.size(),
                },
                &blinded_key)),
            false);

  // Set a bad length for share 1 and expect the import to fail.
  EXPECT_EQ(status_ok(otcrypto_import_blinded_key(
                (otcrypto_const_word32_buf_t){
                    .data = share0.data(),
                    .len = share0.size(),
                },
                (otcrypto_const_word32_buf_t){
                    .data = share1.data(),
                    .len = share1.size() - 1,
                },
                &blinded_key)),
            false);

  // Set a bad length for the keyblob and expect the import to fail.
  otcrypto_blinded_key_t bad_blinded_key = {
      .config = kConfigExportableAesCtr128,
      .keyblob_length = sizeof(keyblob) - 1,
      .keyblob = keyblob,
      .checksum = 0,
  };
  EXPECT_EQ(status_ok(otcrypto_import_blinded_key(
                (otcrypto_const_word32_buf_t){
                    .data = share0.data(),
                    .len = share0.size(),
                },
                (otcrypto_const_word32_buf_t){
                    .data = share1.data(),
                    .len = share1.size(),
                },
                &bad_blinded_key)),
            false);
}

TEST(KeyTransport, BlindedKeyExportBadLengths) {
  std::array<uint32_t, 4> share0 = {0x00010203, 0x04050607, 0x08090a0b,
                                    0x0c0d0e0f};
  std::array<uint32_t, 4> share1 = {0xf0f1f2f3, 0xf4f5f6f7, 0xf8f9fafb,
                                    0xfcfdfeff};

  // Create destination struct.
  uint32_t keyblob[share0.size() * 2];
  otcrypto_blinded_key_t blinded_key = {
      .config = kConfigExportableAesCtr128,
      .keyblob_length = sizeof(keyblob),
      .keyblob = keyblob,
      .checksum = 0,
  };

  // Import the key.
  EXPECT_EQ(status_ok(otcrypto_import_blinded_key(
                (otcrypto_const_word32_buf_t){
                    .data = share0.data(),
                    .len = share0.size(),
                },
                (otcrypto_const_word32_buf_t){
                    .data = share1.data(),
                    .len = share1.size(),
                },
                &blinded_key)),
            true);

  otcrypto_word32_buf_t share_with_good_length = {
      .data = share0.data(),
      .len = share0.size(),
  };
  otcrypto_word32_buf_t share_with_bad_length = {
      .data = share1.data(),
      .len = share1.size() - 1,
  };

  // Set a bad length for share 0 and expect the import to fail.
  EXPECT_EQ(status_ok(otcrypto_export_blinded_key(
                &blinded_key, share_with_bad_length, share_with_good_length)),
            false);

  // Set a bad length for share 1 and expect the import to fail.
  EXPECT_EQ(status_ok(otcrypto_export_blinded_key(
                &blinded_key, share_with_good_length, share_with_bad_length)),
            false);

  // Set a bad length for the keyblob and expect the export to fail.
  otcrypto_blinded_key_t bad_blinded_key = {
      .config = kConfigExportableAesCtr128,
      .keyblob_length = sizeof(keyblob) - 1,
      .keyblob = keyblob,
      .checksum = 0,
  };
  EXPECT_EQ(
      status_ok(otcrypto_export_blinded_key(
          &bad_blinded_key, share_with_good_length, share_with_good_length)),
      false);
}

TEST(KeyTransport, BlindedKeyExportNotExportable) {
  std::array<uint32_t, 4> share0 = {0x00010203, 0x04050607, 0x08090a0b,
                                    0x0c0d0e0f};
  std::array<uint32_t, 4> share1 = {0xf0f1f2f3, 0xf4f5f6f7, 0xf8f9fafb,
                                    0xfcfdfeff};

  // Create destination struct.
  uint32_t keyblob[share0.size() * 2];
  otcrypto_blinded_key_t blinded_key = {
      .config = kConfigNonExportableAesCtr128,
      .keyblob_length = sizeof(keyblob),
      .keyblob = keyblob,
      .checksum = 0,
  };

  // Import the key.
  EXPECT_EQ(status_ok(otcrypto_import_blinded_key(
                (otcrypto_const_word32_buf_t){
                    .data = share0.data(),
                    .len = share0.size(),
                },
                (otcrypto_const_word32_buf_t){
                    .data = share1.data(),
                    .len = share1.size(),
                },
                &blinded_key)),
            true);

  // Expect key export to fail.
  otcrypto_word32_buf_t share0_buf = {
      .data = share0.data(),
      .len = share0.size(),
  };
  otcrypto_word32_buf_t share1_buf = {
      .data = share1.data(),
      .len = share1.size(),
  };
  EXPECT_EQ(status_ok(otcrypto_export_blinded_key(&blinded_key, share0_buf,
                                                  share1_buf)),
            false);
}

TEST(KeyTransport, KeyWrapUnwrapNegative) {
  // The error returns after the argument checks clear the AES block. The
  // KEKs are software keys, so the sideload slot is not cleared.
  rom_test::NiceMockAbsMmio mmio;
  EXPECT_CALL(mmio, Write32(testing::_, testing::_)).Times(0);
  const uint32_t aes_base = dt_aes_primary_reg_block(kDtAes);
  ON_CALL(mmio, Read32(aes_base + AES_STATUS_REG_OFFSET))
      .WillByDefault(testing::Return(1 << AES_STATUS_IDLE_BIT));
  const uint32_t aes_trigger_clear =
      (1 << AES_TRIGGER_KEY_IV_DATA_IN_CLEAR_BIT) |
      (1 << AES_TRIGGER_DATA_OUT_CLEAR_BIT);

  uint32_t target_keyblob[8] = {0};
  otcrypto_blinded_key_t target_key = {
      .config = kConfigNonExportableAesCtr128,
      .keyblob_length = sizeof(target_keyblob),
      .keyblob = target_keyblob,
      .checksum = 0,
  };
  target_key.checksum = integrity_blinded_checksum(&target_key);

  uint32_t kek_keyblob[16] = {0};
  otcrypto_blinded_key_t kek_key = {
      .config = kConfigAesKwp256,
      .keyblob_length = sizeof(kek_keyblob),
      .keyblob = kek_keyblob,
      .checksum = 0,
  };
  kek_key.checksum = integrity_blinded_checksum(&kek_key);

  // The wrapped key buffer must have the exact length, or the bad KEK mode case
  // fails on the length check instead.
  size_t wrapped_len = 0;
  ASSERT_EQ(otcrypto_wrapped_key_len(target_key.config, &wrapped_len).value,
            OTCRYPTO_OK.value);
  ASSERT_GT(wrapped_len, 0u);
  uint32_t wrapped_data[64] = {0};
  ASSERT_LE(wrapped_len, sizeof(wrapped_data) / sizeof(uint32_t));
  otcrypto_word32_buf_t wrapped_buf = {
      .data = wrapped_data,
      .len = wrapped_len,
  };
  otcrypto_const_word32_buf_t const_wrapped_buf = {
      .data = wrapped_data,
      .len = wrapped_len,
  };

  uint32_t work_data[64] = {0};
  otcrypto_word32_buf_t work_buf = {
      .data = work_data,
      .len = sizeof(work_data) / sizeof(uint32_t),
  };

  hardened_bool_t success = kHardenedBoolTrue;

  // Wrap negative tests
  EXPECT_NOT_OK(otcrypto_key_wrap(nullptr, &kek_key, wrapped_buf));
  EXPECT_NOT_OK(otcrypto_key_wrap(&target_key, nullptr, wrapped_buf));

  otcrypto_word32_buf_t wrapped_buf_null = {.data = nullptr,
                                            .len = wrapped_len};
  EXPECT_NOT_OK(otcrypto_key_wrap(&target_key, &kek_key, wrapped_buf_null));

  // Bad KEK mode
  otcrypto_blinded_key_t bad_kek_mode = {
      .config = kConfigNonExportableAesCtr128,
      .keyblob_length = sizeof(kek_keyblob),
      .keyblob = kek_keyblob,
      .checksum = 0,
  };
  bad_kek_mode.checksum = integrity_blinded_checksum(&bad_kek_mode);
  EXPECT_CALL(mmio,
              Write32(aes_base + AES_TRIGGER_REG_OFFSET, aes_trigger_clear));
  EXPECT_NOT_OK(otcrypto_key_wrap(&target_key, &bad_kek_mode, wrapped_buf));

  // Target key checksum error
  otcrypto_blinded_key_t bad_target_chk = target_key;
  bad_target_chk.checksum ^= 0xFFFFFFFF;
  EXPECT_CALL(mmio,
              Write32(aes_base + AES_TRIGGER_REG_OFFSET, aes_trigger_clear));
  EXPECT_NOT_OK(otcrypto_key_wrap(&bad_target_chk, &kek_key, wrapped_buf));

  // Unwrap negative tests
  otcrypto_const_word32_buf_t const_wrapped_buf_null = {.data = nullptr,
                                                        .len = wrapped_len};
  EXPECT_NOT_OK(otcrypto_key_unwrap(const_wrapped_buf_null, &kek_key, &success,
                                    &target_key, work_buf));
  EXPECT_EQ(success, kHardenedBoolFalse);
  success = kHardenedBoolTrue;
  EXPECT_NOT_OK(otcrypto_key_unwrap(const_wrapped_buf, nullptr, &success,
                                    &target_key, work_buf));
  EXPECT_EQ(success, kHardenedBoolFalse);
  EXPECT_NOT_OK(otcrypto_key_unwrap(const_wrapped_buf, &kek_key, nullptr,
                                    &target_key, work_buf));
  success = kHardenedBoolTrue;
  EXPECT_NOT_OK(otcrypto_key_unwrap(const_wrapped_buf, &kek_key, &success,
                                    nullptr, work_buf));
  EXPECT_EQ(success, kHardenedBoolFalse);

  // Bad work buffer
  otcrypto_word32_buf_t work_buf_null = {.data = nullptr, .len = work_buf.len};
  success = kHardenedBoolTrue;
  EXPECT_NOT_OK(otcrypto_key_unwrap(const_wrapped_buf, &kek_key, &success,
                                    &target_key, work_buf_null));
  EXPECT_EQ(success, kHardenedBoolFalse);
  otcrypto_word32_buf_t work_buf_short = {.data = work_data,
                                          .len = wrapped_len - 1};
  success = kHardenedBoolTrue;
  EXPECT_NOT_OK(otcrypto_key_unwrap(const_wrapped_buf, &kek_key, &success,
                                    &target_key, work_buf_short));
  EXPECT_EQ(success, kHardenedBoolFalse);

  // Bad KEK mode
  EXPECT_CALL(mmio,
              Write32(aes_base + AES_TRIGGER_REG_OFFSET, aes_trigger_clear));
  success = kHardenedBoolTrue;
  EXPECT_NOT_OK(otcrypto_key_unwrap(const_wrapped_buf, &bad_kek_mode, &success,
                                    &target_key, work_buf));
  EXPECT_EQ(success, kHardenedBoolFalse);
}

}  // namespace
}  // namespace key_transport_unittest
