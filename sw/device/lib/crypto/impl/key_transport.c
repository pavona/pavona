// Copyright lowRISC contributors (OpenTitan project).
// Copyright zeroRISC Inc.
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

#include "sw/device/lib/crypto/include/key_transport.h"

#include "sw/device/lib/base/hardened.h"
#include "sw/device/lib/base/hardened_memory.h"
#include "sw/device/lib/base/memory.h"
#include "sw/device/lib/crypto/drivers/aes.h"
#include "sw/device/lib/crypto/drivers/entropy.h"
#include "sw/device/lib/crypto/impl/aes_kwp/aes_kwp.h"
#include "sw/device/lib/crypto/impl/integrity.h"
#include "sw/device/lib/crypto/impl/keyblob.h"
#include "sw/device/lib/crypto/impl/status.h"
#include "sw/device/lib/crypto/include/datatypes.h"
#include "sw/device/lib/crypto/include/drbg.h"

// Module ID for status codes.
#define MODULE_ID MAKE_MODULE_ID('k', 't', 'r')

otcrypto_status_t otcrypto_symmetric_keygen(
    otcrypto_const_byte_buf_t perso_string, otcrypto_blinded_key_t *key) {
  if (key == NULL || key->keyblob == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Ensure that the key material is masked with XOR; this will fail on
  // hardware-backed or non-symmetric keys.
  HARDENED_TRY(keyblob_ensure_xor_masked(key->config));

  // Ensure that the entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  // Get pointers to the shares within the keyblob. Fails if the key length
  // doesn't match the mode.
  uint32_t *share0;
  uint32_t *share1;
  HARDENED_TRY(keyblob_to_shares(key, &share0, &share1));

  // Construct buffers to direct the DRBG output into the keyblob.
  otcrypto_word32_buf_t share0_buf = {
      .data = share0,
      .len = keyblob_share_num_words(key->config),
  };
  otcrypto_word32_buf_t share1_buf = {
      .data = share1,
      .len = keyblob_share_num_words(key->config),
  };

  // Randomize the memory before writing the shares.
  hardened_memshred(share0_buf.data, share0_buf.len);
  hardened_memshred(share1_buf.data, share1_buf.len);

  // Construct an empty buffer for the "additional input" to the DRBG generate
  // function.
  otcrypto_const_byte_buf_t empty = {.data = NULL, .len = 0};

  // Generate each share of the key independently.
  HARDENED_TRY(otcrypto_drbg_instantiate(perso_string));
  HARDENED_TRY(otcrypto_drbg_generate(empty, share0_buf));
  HARDENED_TRY(otcrypto_drbg_generate(empty, share1_buf));

  // Populate the checksum and return.
  key->checksum = integrity_blinded_checksum(key);
  return OTCRYPTO_OK;
}

otcrypto_status_t otcrypto_hw_backed_key(uint32_t version,
                                         otcrypto_const_word32_buf_t salt,
                                         otcrypto_blinded_key_t *key) {
  if (key == NULL || key->keyblob == NULL ||
      (salt.data == NULL && salt.len != 0)) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Ensure that keyblob length is at least the minimum word count, that it
  // makes exactly enough space for the salt and version, and that the keyblob
  // config indicates a hardware backed key.
  if (key->keyblob_length != sizeof(version) + salt.len * sizeof(uint32_t) ||
      key->config.hw_backed != kHardenedBoolTrue) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Get the key type from the top 16 bits of the full mode and ensure that it
  // is not RSA. All other key types are acceptable for hardware-backed keys.
  otcrypto_key_type_t key_type =
      (otcrypto_key_type_t)(key->config.key_mode >> 16);
  if (key_type == kOtcryptoKeyTypeRsa) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Copy the version and salt into the keyblob.
  key->keyblob[0] = version;
  memcpy(&key->keyblob[1], salt.data, salt.len * sizeof(uint32_t));

  // Set the checksum.
  key->checksum = integrity_blinded_checksum(key);

  return OTCRYPTO_OK;
}

otcrypto_status_t otcrypto_wrapped_key_len(const otcrypto_key_config_t config,
                                           size_t *wrapped_num_words) {
  if (wrapped_num_words == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Check that the total wrapped key length will fit in 32 bits.
  size_t config_num_words = sizeof(otcrypto_key_config_t) / sizeof(uint32_t);
  size_t keyblob_words = 0;
  TRY(keyblob_num_words(config, &keyblob_words));
  if (keyblob_words > UINT32_MAX - config_num_words - 2) {
    return OTCRYPTO_BAD_ARGS;
  }

  // A wrapped key includes:
  //   - The full key configuration
  //   - The key checksum (32 bits)
  //   - The keyblob length (in words) as a 32-bit word
  //   - The keyblob
  *wrapped_num_words = config_num_words + 2 + keyblob_words;

  // We need to add 64 bits for the AES-KWP prefix.
  *wrapped_num_words += 2;

  // The number of words needs to be rounded up to the next multiple of 64 bits.
  if (*wrapped_num_words % 2 == 1) {
    *wrapped_num_words += 1;
  }

  return OTCRYPTO_OK;
}

/**
 * Extract an AES-KWP key encryption key from the blinded key struct.
 *
 * Also checks the key's integrity and mode.
 *
 * @param key_kek Blinded key encryption key.
 * @param sideloaded Whether the caller clears the sideload slot; must be
 *   `kHardenedBoolTrue` for a hardware-backed key.
 * @param[out] aes_key Destination AES key struct.
 * @return Result of the operation.
 */
OT_WARN_UNUSED_RESULT
static status_t aes_kwp_key_construct(const otcrypto_blinded_key_t *key_kek,
                                      hardened_bool_t sideloaded,
                                      aes_key_t *aes_key) {
  // Key integrity check.
  if (launder32(integrity_blinded_key_check(key_kek)) != kHardenedBoolTrue) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(integrity_blinded_key_check(key_kek), kHardenedBoolTrue);

  // Check the key mode.
  if (launder32((uint32_t)key_kek->config.key_mode) != kOtcryptoKeyModeAesKwp) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(key_kek->config.key_mode, kOtcryptoKeyModeAesKwp);

  // Set the mode of the underlying AES key to ECB (since this is the
  // underlying block cipher mode for KWP).
  aes_key->mode = kAesCipherModeEcb;

  if (launder32(key_kek->config.hw_backed) == kHardenedBoolTrue) {
    HARDENED_CHECK_EQ(key_kek->config.hw_backed, kHardenedBoolTrue);
    // Never sideload a key that the caller would not clear.
    HARDENED_CHECK_EQ(sideloaded, kHardenedBoolTrue);

    // Call keymgr to sideload the key into AES.
    keymgr_diversification_t diversification;
    HARDENED_TRY(keyblob_to_keymgr_diversification(key_kek, &diversification));
    otcrypto_key_cdi_t cdi_sel = key_kek->config.cdi;
    switch (launder32(cdi_sel)) {
      case kOtcryptoKeyCdiSealing:
        HARDENED_CHECK_EQ(cdi_sel, kOtcryptoKeyCdiSealing);
#ifdef HAS_KEYMGR_DPE
        HARDENED_TRY(
            keymgr_generate_key_aes(diversification, kKeymgrSlotSealing));
#else
        HARDENED_TRY(
            keymgr_generate_key_aes(diversification, kKeymgrCdiSealing));
#endif
        break;
      case kOtcryptoKeyCdiAttestation:
        HARDENED_CHECK_EQ(cdi_sel, kOtcryptoKeyCdiAttestation);
#ifdef HAS_KEYMGR_DPE
        HARDENED_TRY(
            keymgr_generate_key_aes(diversification, kKeymgrSlotAttestation));
#else
        HARDENED_TRY(
            keymgr_generate_key_aes(diversification, kKeymgrCdiAttestation));
#endif
        break;
      default:
        HARDENED_TRAP();
        break;
    }
    aes_key->key_shares[0] = NULL;
    aes_key->key_shares[1] = NULL;
  } else if (launder32(key_kek->config.hw_backed) == kHardenedBoolFalse) {
    HARDENED_CHECK_EQ(key_kek->config.hw_backed, kHardenedBoolFalse);

    // Get pointers to the individual shares.
    uint32_t *share0;
    uint32_t *share1;
    HARDENED_TRY(keyblob_to_shares(key_kek, &share0, &share1));
    aes_key->key_shares[0] = share0;
    aes_key->key_shares[1] = share1;
  } else {
    return OTCRYPTO_BAD_ARGS;
  }
  aes_key->sideload = key_kek->config.hw_backed;

  // Set the AES key length (in words).
  aes_key->key_len = keyblob_share_num_words(key_kek->config);

  return OTCRYPTO_OK;
}

/**
 * Clear the AES block and, unless the key is a software key, the sideload slot.
 *
 * Runs both clears regardless of errors and returns the first error. Any value
 * of `sideloaded` other than `kHardenedBoolFalse` clears the slot, so a
 * corrupted flag does not skip the clear.
 *
 * @param sideloaded `kHardenedBoolFalse` only if the key is a software key.
 * @return Result of the operation (OK or error).
 */
OT_WARN_UNUSED_RESULT
static status_t hw_cleanup(hardened_bool_t sideloaded) {
  status_t aes_result = aes_clear();
  status_t sideload_result = OTCRYPTO_OK;
  if (launder32(sideloaded) != kHardenedBoolFalse) {
    sideload_result = keymgr_sideload_clear_aes();
  } else {
    HARDENED_CHECK_EQ(sideloaded, kHardenedBoolFalse);
  }
  HARDENED_TRY(aes_result);
  return sideload_result;
}

/**
 * Perform the key wrapping of `otcrypto_key_wrap()`.
 *
 * The caller must check the pointers, `hw_backed` and the entropy complex,
 * and run `hw_cleanup()` with `sideloaded` on every exit.
 *
 * @param key_to_wrap Blinded key to be wrapped.
 * @param key_kek Blinded key encryption key.
 * @param[out] wrapped_key Wrapped key.
 * @param[in,out] sideloaded Starts as `kHardenedBoolTrue`; set to
 *   `kHardenedBoolFalse` for a software key encryption key.
 * @return Result of the operation.
 */
OT_WARN_UNUSED_RESULT
static otcrypto_status_t key_wrap_impl(
    const otcrypto_blinded_key_t *key_to_wrap,
    const otcrypto_blinded_key_t *key_kek, otcrypto_word32_buf_t wrapped_key,
    hardened_bool_t *sideloaded) {
  // Only a software key skips the sideload clear. Decide it before anything
  // can fail.
  if (launder32(key_kek->config.hw_backed) == kHardenedBoolFalse) {
    HARDENED_CHECK_EQ(key_kek->config.hw_backed, kHardenedBoolFalse);
    *sideloaded = kHardenedBoolFalse;
  }

  // Check the integrity of the key material we are wrapping.
  if (launder32(integrity_blinded_key_check(key_to_wrap)) !=
      kHardenedBoolTrue) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(integrity_blinded_key_check(key_to_wrap),
                    kHardenedBoolTrue);

  // Check the length of the output buffer.
  size_t exp_len;
  HARDENED_TRY(otcrypto_wrapped_key_len(key_to_wrap->config, &exp_len));
  if (wrapped_key.len != exp_len) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Check the integrity/lengths/mode of the key encryption key, and construct
  // an internal AES key.
  aes_key_t kek;
  HARDENED_TRY(aes_kwp_key_construct(key_kek, *sideloaded, &kek));
  HARDENED_CHECK_EQ(*sideloaded, kek.sideload);

  // Check the keyblob length.
  HARDENED_TRY(check_keyblob_length(key_to_wrap));

  // Check that the configuration is aligned.
  if (misalignment32_of((uintptr_t)&key_to_wrap->config) != 0) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Create the plaintext by copying the key configuration, checksum, keyblob
  // length, and keyblob into a buffer.
  uint32_t config_words = sizeof(otcrypto_key_config_t) / sizeof(uint32_t);
  size_t keyblob_words = key_to_wrap->keyblob_length / sizeof(uint32_t);
  size_t plaintext_num_words = config_words + 2 + keyblob_words;
  uint32_t *plaintext = wrapped_key.data;
  hardened_memshred(plaintext, plaintext_num_words);
  hardened_memcpy(plaintext, (const uint32_t *)&key_to_wrap->config,
                  config_words);
  plaintext[config_words] = key_to_wrap->checksum;
  plaintext[config_words + 1] = (uint32_t)keyblob_words;
  hardened_memcpy(plaintext + config_words + 2, key_to_wrap->keyblob,
                  keyblob_words);

  // Wrap the key.
  status_t err =
      aes_kwp_wrap(kek, plaintext, plaintext_num_words * sizeof(uint32_t));
  if (launder32(OT_UNSIGNED(err.value)) != kHardenedBoolTrue) {
    hardened_memshred(wrapped_key.data, wrapped_key.len);
    return err;
  }
  HARDENED_CHECK_EQ(err.value, kHardenedBoolTrue);
  return OTCRYPTO_OK;
}

otcrypto_status_t otcrypto_key_wrap(const otcrypto_blinded_key_t *key_to_wrap,
                                    const otcrypto_blinded_key_t *key_kek,
                                    otcrypto_word32_buf_t wrapped_key) {
  if (key_to_wrap == NULL || key_to_wrap->keyblob == NULL || key_kek == NULL ||
      key_kek->keyblob == NULL || wrapped_key.data == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Reject an invalid `hw_backed` before any hardware access, so that the
  // sideload slot is cleared only for a hardware-backed key.
  if (launder32(key_kek->config.hw_backed) != kHardenedBoolTrue &&
      launder32(key_kek->config.hw_backed) != kHardenedBoolFalse) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Ensure the entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  // Clear the hardware on every exit after the `_impl()` call. The exits above
  // return before the AES block or the sideload slot is used.
  hardened_bool_t sideloaded = kHardenedBoolTrue;
  otcrypto_status_t result =
      key_wrap_impl(key_to_wrap, key_kek, wrapped_key, &sideloaded);
  status_t cleanup_result = hw_cleanup(sideloaded);

  // On a failed call, return its error (the first one) even if the cleanup
  // failed too.
  HARDENED_TRY(result);
  return cleanup_result;
}

/**
 * Perform the key unwrapping of `otcrypto_key_unwrap()`.
 *
 * The caller must check the pointers, `hw_backed` and the entropy complex,
 * and run `hw_cleanup()` with `sideloaded` on every exit.
 *
 * @param wrapped_key Wrapped key.
 * @param key_kek Blinded key encryption key.
 * @param[out] success Whether the wrapped key was valid.
 * @param[out] unwrapped_key Resulting unwrapped blinded key.
 * @param work Work buffer at least as long as `wrapped_key`.
 * @param[in,out] sideloaded Starts as `kHardenedBoolTrue`; set to
 *   `kHardenedBoolFalse` for a software key encryption key.
 * @return Result of the operation.
 */
OT_WARN_UNUSED_RESULT
static otcrypto_status_t key_unwrap_impl(
    otcrypto_const_word32_buf_t wrapped_key,
    const otcrypto_blinded_key_t *key_kek, hardened_bool_t *success,
    otcrypto_blinded_key_t *unwrapped_key, otcrypto_word32_buf_t work,
    hardened_bool_t *sideloaded) {
  // Only a software key skips the sideload clear. Decide it before anything
  // can fail.
  if (launder32(key_kek->config.hw_backed) == kHardenedBoolFalse) {
    HARDENED_CHECK_EQ(key_kek->config.hw_backed, kHardenedBoolFalse);
    *sideloaded = kHardenedBoolFalse;
  }

  // Check the integrity/lengths/mode of the key encryption key, and construct
  // an internal AES key.
  aes_key_t kek;
  HARDENED_TRY(aes_kwp_key_construct(key_kek, *sideloaded, &kek));
  HARDENED_CHECK_EQ(*sideloaded, kek.sideload);

  // Check that the configuration is aligned.
  if (misalignment32_of((uintptr_t)&unwrapped_key->config) != 0) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Copy the wrapped key into the work buffer, unless they are the same.
  if (work.data != wrapped_key.data) {
    memcpy(work.data, wrapped_key.data, wrapped_key.len * sizeof(uint32_t));
  }

  // Unwrap the key in place.
  uint32_t *plaintext = work.data;
  size_t plaintext_len;
  status_t err =
      aes_kwp_unwrap(kek, plaintext, wrapped_key.len * sizeof(uint32_t),
                     success, &plaintext_len);
  if (launder32(OT_UNSIGNED(err.value)) != kHardenedBoolTrue) {
    hardened_memshred(work.data, wrapped_key.len);
    return err;
  }
  HARDENED_CHECK_EQ(err.value, kHardenedBoolTrue);

  if (launder32(*success) != kHardenedBoolTrue) {
    *success = kHardenedBoolFalse;
    return OTCRYPTO_OK;
  }
  HARDENED_CHECK_EQ(*success, kHardenedBoolTrue);

  // Set back to false while we check other conditions.
  *success = kHardenedBoolFalse;

  // Extract the key configuration.
  uint32_t config_words = sizeof(otcrypto_key_config_t) / sizeof(uint32_t);
  hardened_memcpy((uint32_t *)&unwrapped_key->config, plaintext, config_words);

  // Extract the checksum and keyblob length.
  unwrapped_key->checksum = plaintext[config_words];
  uint32_t keyblob_words = plaintext[config_words + 1];

  // Check the that the keyblob word count in the plaintext is valid.
  if (unwrapped_key->config.hw_backed == kHardenedBoolFalse) {
    size_t keyblob_exp_words = 0;
    status_t num_words_status =
        keyblob_num_words(unwrapped_key->config, &keyblob_exp_words);
    if (launder32(OT_UNSIGNED(num_words_status.value)) != kHardenedBoolTrue ||
        keyblob_words != keyblob_exp_words) {
      hardened_memshred(work.data, wrapped_key.len);
      *success = kHardenedBoolFalse;
      return OTCRYPTO_OK;
    }
  } else {
    // Invalid value for hw_backed
    hardened_memshred(work.data, wrapped_key.len);
    *success = kHardenedBoolFalse;
    return OTCRYPTO_OK;
  }

  // Extract the keyblob.
  if (unwrapped_key->keyblob_length != keyblob_words * sizeof(uint32_t)) {
    hardened_memshred(work.data, wrapped_key.len);
    return OTCRYPTO_BAD_ARGS;
  }
  hardened_memcpy(unwrapped_key->keyblob, plaintext + config_words + 2,
                  keyblob_words);
  hardened_memshred(work.data, wrapped_key.len);

  // Finally, check the integrity of the key material we unwrapped.
  *success = integrity_blinded_key_check(unwrapped_key);
  return OTCRYPTO_OK;
}

otcrypto_status_t otcrypto_key_unwrap(otcrypto_const_word32_buf_t wrapped_key,
                                      const otcrypto_blinded_key_t *key_kek,
                                      hardened_bool_t *success,
                                      otcrypto_blinded_key_t *unwrapped_key,
                                      otcrypto_word32_buf_t work) {
  if (success == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }
  *success = kHardenedBoolFalse;

  if (wrapped_key.data == NULL || key_kek == NULL || key_kek->keyblob == NULL ||
      unwrapped_key == NULL || unwrapped_key->keyblob == NULL ||
      work.data == NULL || work.len < wrapped_key.len) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Reject an invalid `hw_backed` before any hardware access, so that the
  // sideload slot is cleared only for a hardware-backed key.
  if (launder32(key_kek->config.hw_backed) != kHardenedBoolTrue &&
      launder32(key_kek->config.hw_backed) != kHardenedBoolFalse) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Ensure the entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  // Clear the hardware on every exit after the `_impl()` call. The exits above
  // return before the AES block or the sideload slot is used.
  hardened_bool_t sideloaded = kHardenedBoolTrue;
  otcrypto_status_t result = key_unwrap_impl(wrapped_key, key_kek, success,
                                             unwrapped_key, work, &sideloaded);
  status_t cleanup_result = hw_cleanup(sideloaded);

  // Never report a valid key on an error return.
  if (launder32(OT_UNSIGNED(result.value)) != kHardenedBoolTrue ||
      launder32(OT_UNSIGNED(cleanup_result.value)) != kHardenedBoolTrue) {
    *success = kHardenedBoolFalse;
  }

  // On a failed call, return its error (the first one) even if the cleanup
  // failed too.
  HARDENED_TRY(result);

  // If the wrapped key is invalid or the cleanup failed, also shred the
  // unwrapped key.
  if (launder32(OT_UNSIGNED(cleanup_result.value)) != kHardenedBoolTrue ||
      launder32(*success) != kHardenedBoolTrue) {
    hardened_memshred(unwrapped_key->keyblob,
                      unwrapped_key->keyblob_length / sizeof(uint32_t));
    return cleanup_result;
  }
  HARDENED_CHECK_EQ(cleanup_result.value, kHardenedBoolTrue);
  HARDENED_CHECK_EQ(*success, kHardenedBoolTrue);
  return OTCRYPTO_OK;
}

otcrypto_status_t otcrypto_import_blinded_key(
    const otcrypto_const_word32_buf_t key_share0,
    const otcrypto_const_word32_buf_t key_share1,
    otcrypto_blinded_key_t *blinded_key) {
  if (blinded_key == NULL || blinded_key->keyblob == NULL ||
      key_share0.data == NULL || key_share1.data == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Ensure the key is symmetric and not hardware-backed.
  HARDENED_TRY(keyblob_ensure_xor_masked(blinded_key->config));

  // Check the lengths of the shares.
  size_t share_words = launderw(keyblob_share_num_words(blinded_key->config));
  if (launderw(key_share0.len) != share_words ||
      launderw(key_share1.len) != share_words) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(key_share0.len,
                    keyblob_share_num_words(blinded_key->config));
  HARDENED_CHECK_EQ(key_share1.len,
                    keyblob_share_num_words(blinded_key->config));

  // Check the length of the keyblob.
  HARDENED_TRY(check_keyblob_length(blinded_key));

  // Construct the blinded key.
  HARDENED_TRY(keyblob_from_shares(key_share0.data, key_share1.data,
                                   blinded_key->config, blinded_key->keyblob));
  blinded_key->checksum = integrity_blinded_checksum(blinded_key);
  return OTCRYPTO_OK;
}

otcrypto_status_t otcrypto_export_blinded_key(
    const otcrypto_blinded_key_t *blinded_key, otcrypto_word32_buf_t key_share0,
    otcrypto_word32_buf_t key_share1) {
  if (blinded_key == NULL || blinded_key->keyblob == NULL ||
      key_share0.data == NULL || key_share1.data == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Ensure the entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  // Check key integrity.
  if (launder32(integrity_blinded_key_check(blinded_key)) !=
      kHardenedBoolTrue) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(integrity_blinded_key_check(blinded_key),
                    kHardenedBoolTrue);

  // Ensure the key is symmetric and not hardware-backed.
  HARDENED_TRY(keyblob_ensure_xor_masked(blinded_key->config));

  // Check that key is exportable.
  if (launder32(blinded_key->config.exportable) != kHardenedBoolTrue) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(blinded_key->config.exportable, kHardenedBoolTrue);

  // Check the lengths of the shares.
  size_t share_words = launderw(keyblob_share_num_words(blinded_key->config));
  if (launderw(key_share0.len) != share_words ||
      launderw(key_share1.len) != share_words) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(key_share0.len,
                    keyblob_share_num_words(blinded_key->config));
  HARDENED_CHECK_EQ(key_share1.len,
                    keyblob_share_num_words(blinded_key->config));

  // Randomize the destination buffers.
  hardened_memshred(key_share0.data, key_share0.len);
  hardened_memshred(key_share1.data, key_share1.len);

  // Check the length of the keyblob.
  HARDENED_TRY(check_keyblob_length(blinded_key));

  // Get pointers to the internal shares and copy them into output buffers.
  uint32_t *keyblob_share0;
  uint32_t *keyblob_share1;
  HARDENED_TRY(
      keyblob_to_shares(blinded_key, &keyblob_share0, &keyblob_share1));
  hardened_memcpy(key_share0.data, keyblob_share0, key_share0.len);
  hardened_memcpy(key_share1.data, keyblob_share1, key_share1.len);
  return OTCRYPTO_OK;
}
