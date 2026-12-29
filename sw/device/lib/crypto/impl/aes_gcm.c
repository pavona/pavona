// Copyright lowRISC contributors (OpenTitan project).
// Copyright zeroRISC Inc.
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

#include "sw/device/lib/crypto/include/aes_gcm.h"

#include "sw/device/lib/base/crc32.h"
#include "sw/device/lib/base/hardened.h"
#include "sw/device/lib/base/hardened_memory.h"
#include "sw/device/lib/base/math.h"
#include "sw/device/lib/base/memory.h"
#include "sw/device/lib/crypto/drivers/aes.h"
#include "sw/device/lib/crypto/drivers/entropy.h"
#include "sw/device/lib/crypto/drivers/rv_core_ibex.h"
#include "sw/device/lib/crypto/impl/aes_gcm/aes_gcm.h"
#include "sw/device/lib/crypto/impl/aes_gcm/ghash.h"
#include "sw/device/lib/crypto/impl/integrity.h"
#include "sw/device/lib/crypto/impl/keyblob.h"
#include "sw/device/lib/crypto/impl/status.h"
#include "sw/device/lib/crypto/include/datatypes.h"

#ifdef HAS_KEYMGR_DPE
#include "sw/device/lib/crypto/drivers/keymgr_dpe.h"
#else
#include "sw/device/lib/crypto/drivers/keymgr.h"
#endif

// Module ID for status codes.
#define MODULE_ID MAKE_MODULE_ID('a', 'g', 'c')

// Check GHASH context size against the underlying implementation.
static_assert(sizeof(((otcrypto_aes_gcm_context_t *)0)->data) >=
                  sizeof(aes_gcm_context_t),
              "Size of AES-GCM context object for top-level API must be at "
              "least as large as the context for the "
              "underlying implementation.");
static_assert(alignof(aes_gcm_context_t) >= alignof(uint32_t),
              "Internal AES-GCM context object must be word-aligned for use "
              "with `hardened_memcpy`.");
static_assert(sizeof(otcrypto_key_config_t) % sizeof(uint32_t) == 0,
              "Key configuration size should be a multiple of 32 bits");

// Ensure the internal AES-GCM context size is a multiple of the word size and
// calculate the number of words.
static_assert(sizeof(aes_gcm_context_t) % sizeof(uint32_t) == 0,
              "Internal AES-GCM context object must be a multiple of the word "
              "size for use with `hardened_memcpy`.");
enum {
  kAesGcmContextNumWords = sizeof(aes_gcm_context_t) / sizeof(uint32_t),
  /** Maximum AES key length (256 bits) in 32-bit words. */
  kAesGcmMaxKeyWords = 256 / 32,
};

/**
 * Clear the AES block and, unless the key is a software key, the sideload slot.
 *
 * It is important to clear the sideload slot before returning to the caller so
 * that other applications can't access the key in between operations. Any
 * value other than `kHardenedBoolFalse` clears the slot, so a corrupted flag
 * does not skip the clear.
 *
 * Runs both clears regardless of errors and returns the first error.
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
 * Compute the checksum of an AES-GCM context.
 *
 * Call this routine after creating or modifying the AES-GCM context.
 *
 * @param ctx AES-GCM context.
 * @returns Checksum value.
 */
static inline uint32_t aes_gcm_context_integrity_checksum(
    const otcrypto_aes_gcm_context_t *ctx) {
  return crc32(ctx->data, sizeof(ctx->data));
}

/**
 * Perform an integrity check on the AES-GCM context.
 *
 * Returns `kHardenedBoolTrue` if the check passed and `kHardenedBoolFalse`
 * otherwise.
 *
 * @param ctx AES-GCM context.
 * @returns Whether the integrity check passed.
 */
OT_WARN_UNUSED_RESULT
static hardened_bool_t aes_gcm_context_integrity_checksum_check(
    const otcrypto_aes_gcm_context_t *ctx) {
  if (launder32(ctx->checksum) ==
      launder32(aes_gcm_context_integrity_checksum(ctx))) {
    HARDENED_CHECK_EQ(ctx->checksum, aes_gcm_context_integrity_checksum(ctx));
    return kHardenedBoolTrue;
  }
  return kHardenedBoolFalse;
}

/**
 * Save an AES-GCM context.
 *
 * @param internal_ctx Internal context object to save.
 * @param[out] api_ctx Resulting API-facing context object.
 */
static inline void gcm_context_save(aes_gcm_context_t *internal_ctx,
                                    otcrypto_aes_gcm_context_t *api_ctx) {
  hardened_memcpy(api_ctx->data, (uint32_t *)internal_ctx,
                  kAesGcmContextNumWords);
  api_ctx->checksum = aes_gcm_context_integrity_checksum(api_ctx);
}

/**
 * Restore an AES-GCM context.
 *
 * @param api_ctx API-facing context object to restore from.
 * @param[out] internal_ctx Resulting internal context object.
 */
static inline void gcm_context_restore(otcrypto_aes_gcm_context_t *api_ctx,
                                       aes_gcm_context_t *internal_ctx) {
  HARDENED_CHECK_EQ(aes_gcm_context_integrity_checksum_check(api_ctx),
                    kHardenedBoolTrue);
  hardened_memcpy((uint32_t *)internal_ctx, api_ctx->data,
                  kAesGcmContextNumWords);
}

/**
 * Remask the key if it is not sideloaded.
 *
 * Generate a fresh mask and apply it to the current key.
 *
 * @param[in,out] internal_ctx Internal context object.
 * @return Result of the operation.
 */
OT_WARN_UNUSED_RESULT
static status_t gcm_remask_key(aes_gcm_context_t *internal_ctx) {
  if (launder32(internal_ctx->key.sideload) == kHardenedBoolFalse) {
    HARDENED_CHECK_EQ(internal_ctx->key.sideload, kHardenedBoolFalse);

    // Generate a fresh mask the size of one share.
    HARDENED_CHECK_LE(internal_ctx->key.key_len, kAesGcmMaxKeyWords);
    uint32_t mask[kAesGcmMaxKeyWords];
    hardened_memshred(mask, internal_ctx->key.key_len);

    // XOR each share with the mask.
    hardened_xor((uint32_t *)internal_ctx->key.key_shares[0], mask,
                 internal_ctx->key.key_len);
    hardened_xor((uint32_t *)internal_ctx->key.key_shares[1], mask,
                 internal_ctx->key.key_len);

    // Shred the mask.
    hardened_memshred(mask, ARRAYSIZE(mask));
  } else {
    HARDENED_CHECK_EQ(internal_ctx->key.sideload, kHardenedBoolTrue);
  }

  return OTCRYPTO_OK;
}

/**
 * Construct the underlying AES key for AES-GCM.
 *
 * Also performs integrity, mode, and null-pointer checks on the key.
 *
 * Re-masks the key after checking its integrity. The caller should ensure the
 * entropy complex is up before calling this function.
 *
 * @param blinded_key Blinded key struct.
 * @param[out] aes_key Destination AES key struct.
 * @return Result of the operation.
 */
OT_WARN_UNUSED_RESULT
static status_t aes_gcm_key_construct(otcrypto_blinded_key_t *blinded_key,
                                      aes_key_t *aes_key) {
  // Key integrity check.
  if (launder32(integrity_blinded_key_check(blinded_key)) !=
      kHardenedBoolTrue) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(integrity_blinded_key_check(blinded_key),
                    kHardenedBoolTrue);

  // Check the key mode.
  if (launder32((uint32_t)blinded_key->config.key_mode) !=
      kOtcryptoKeyModeAesGcm) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(blinded_key->config.key_mode, kOtcryptoKeyModeAesGcm);

  // Set the mode of the underlying AES key to CTR (since this is the
  // underlying block cipher mode for GCM).
  aes_key->mode = kAesCipherModeCtr;

  // Set the AES key length (in words).
  aes_key->key_len = keyblob_share_num_words(blinded_key->config);

  // Set the key CDI.
  otcrypto_key_cdi_t cdi = blinded_key->config.cdi;
  switch (launder32(blinded_key->config.cdi)) {
    case kOtcryptoKeyCdiSealing:
      HARDENED_CHECK_EQ(cdi, kOtcryptoKeyCdiSealing);
      aes_key->cdi = kAesKeyCdiSealing;
      break;
    case kOtcryptoKeyCdiAttestation:
      HARDENED_CHECK_EQ(cdi, kOtcryptoKeyCdiAttestation);
      aes_key->cdi = kAesKeyCdiAttestation;
      break;
    default:
      HARDENED_TRAP();
      break;
  }

  // Check for null pointer.
  if (blinded_key->keyblob == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  if (launder32(blinded_key->config.hw_backed) == kHardenedBoolTrue) {
    // In this case, we use an implementation-specific representation; the
    // first "share" is the keyblob and the second share is ignored.
    aes_key->key_shares[0] = blinded_key->keyblob;
    aes_key->key_shares[1] = NULL;
    aes_key->sideload = launder32(kHardenedBoolTrue);
  } else if (launder32(blinded_key->config.hw_backed) == kHardenedBoolFalse) {
    HARDENED_CHECK_EQ(blinded_key->config.hw_backed, kHardenedBoolFalse);

    // Remask the key.
    HARDENED_TRY(keyblob_remask(blinded_key));

    // Get pointers to the individual shares.
    uint32_t *share0;
    uint32_t *share1;
    HARDENED_TRY(keyblob_to_shares(blinded_key, &share0, &share1));
    aes_key->key_shares[0] = share0;
    aes_key->key_shares[1] = share1;
    aes_key->sideload = launder32(kHardenedBoolFalse);
  } else {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(aes_key->sideload, blinded_key->config.hw_backed);

  return OTCRYPTO_OK;
}

/**
 * Checks if the given byte-length matches the tag length enum value.
 *
 * @param word_len Allocated tag length in 32-bit words.
 * @param tag_len Tag length enum value.
 * @return OK if the tag length is acceptable, BAD_ARGS otherwise.
 */
OT_WARN_UNUSED_RESULT
static status_t aes_gcm_check_tag_length(size_t word_len,
                                         otcrypto_aes_gcm_tag_len_t tag_len) {
  size_t bit_len = 0;
  switch (launder32(tag_len)) {
    case kOtcryptoAesGcmTagLen128:
      HARDENED_CHECK_EQ(tag_len, kOtcryptoAesGcmTagLen128);
      bit_len = 128;
      break;
    case kOtcryptoAesGcmTagLen96:
      HARDENED_CHECK_EQ(tag_len, kOtcryptoAesGcmTagLen96);
      bit_len = 96;
      break;
    case kOtcryptoAesGcmTagLen64:
      HARDENED_CHECK_EQ(tag_len, kOtcryptoAesGcmTagLen64);
      bit_len = 64;
      break;
    case kOtcryptoAesGcmTagLen32:
      HARDENED_CHECK_EQ(tag_len, kOtcryptoAesGcmTagLen32);
      bit_len = 32;
      break;
    default:
      // Invalid tag length.
      return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_GT(launderw(bit_len), 0);
  HARDENED_CHECK_EQ(launderw(bit_len) % 32, 0);

  if (launderw(word_len) != launderw(bit_len / 32)) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(word_len, bit_len / 32);

  // Extra hardening checks; the word length must be nonzero and at most the
  // size of an AES block.
  HARDENED_CHECK_LT(0, word_len);
  HARDENED_CHECK_LE(word_len, kAesBlockNumWords);

  return OTCRYPTO_OK;
}

/**
 * Actuate the key manager to generate a sideloaded AES-GCM key.
 *
 * The AES driver will not load or clear sideloaded keys by itself, so we need
 * to do it separately at each stage of the AES-GCM operation.
 *
 * Sideloaded keys are stored in the `aes_key_t` struct in a format specific to
 * this AES-GCM implementation: the first "key share" is the diversification
 * data as it would be stored in a blinded keyblob, and the second "share" is
 * completely ignored.
 *
 * If the key is not a sideloaded key, this function does nothing.
 *
 * @param key Key to load.
 * @return OK or errror.
 */
OT_WARN_UNUSED_RESULT
static status_t load_key_if_sideloaded(const aes_key_t key) {
  if (launder32(key.sideload) == kHardenedBoolFalse) {
    return OTCRYPTO_OK;
  } else if (launder32(key.sideload) != kHardenedBoolTrue) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(key.sideload, kHardenedBoolTrue);
  keymgr_diversification_t diversification;
  uint32_t key_bytelen = (uint32_t)(key.key_len * sizeof(uint32_t));
  HARDENED_TRY(keyblob_buffer_to_keymgr_diversification(
      key.key_shares[0], key_bytelen, kOtcryptoKeyModeAesGcm,
      &diversification));
  switch (launder32(key.cdi)) {
    case kOtcryptoKeyCdiSealing:
      HARDENED_CHECK_EQ(key.cdi, kOtcryptoKeyCdiSealing);
#ifdef HAS_KEYMGR_DPE
      return keymgr_generate_key_aes(diversification, kKeymgrSlotSealing);
#else
      return keymgr_generate_key_aes(diversification, kKeymgrCdiSealing);
#endif
      break;
    case kOtcryptoKeyCdiAttestation:
      HARDENED_CHECK_EQ(key.cdi, kOtcryptoKeyCdiAttestation);
#ifdef HAS_KEYMGR_DPE
      return keymgr_generate_key_aes(diversification, kKeymgrSlotAttestation);
#else
      return keymgr_generate_key_aes(diversification, kKeymgrCdiAttestation);
#endif
      break;
    default:
      HARDENED_TRAP();
      return OTCRYPTO_FATAL_ERR;
  }
}

/**
 * Perform the AES-GCM encryption of `otcrypto_aes_gcm_encrypt()`.
 *
 * The caller must check the arguments, disable the iCache, and run
 * `hw_cleanup()` with `sideloaded` on every exit.
 *
 * @param key Blinded key struct.
 * @param plaintext Input data.
 * @param iv Initialization vector.
 * @param aad Associated data.
 * @param[out] ciphertext Output data.
 * @param[out] auth_tag Authentication tag.
 * @param[in,out] sideloaded Starts as `kHardenedBoolTrue`; set to
 *   `kHardenedBoolFalse` for a software key.
 * @return Result of the operation.
 */
OT_WARN_UNUSED_RESULT
static otcrypto_status_t aes_gcm_encrypt_impl(
    otcrypto_blinded_key_t *key, otcrypto_const_byte_buf_t plaintext,
    otcrypto_const_word32_buf_t iv, otcrypto_const_byte_buf_t aad,
    otcrypto_byte_buf_t ciphertext, otcrypto_word32_buf_t auth_tag,
    hardened_bool_t *sideloaded) {
  // Only a software key skips the sideload clear. Decide it before anything
  // can fail.
  if (launder32(key->config.hw_backed) == kHardenedBoolFalse) {
    HARDENED_CHECK_EQ(key->config.hw_backed, kHardenedBoolFalse);
    *sideloaded = kHardenedBoolFalse;
  }

  // Construct the AES key.
  aes_key_t aes_key;
  HARDENED_TRY(aes_gcm_key_construct(key, &aes_key));
  HARDENED_CHECK_EQ(*sideloaded, aes_key.sideload);
  HARDENED_TRY(load_key_if_sideloaded(aes_key));

  // Call the core encryption operation.
  HARDENED_TRY(aes_gcm_encrypt(aes_key, iv.len, iv.data, plaintext.len,
                               plaintext.data, aad.len, aad.data, auth_tag.len,
                               auth_tag.data, ciphertext.data));

  return OTCRYPTO_OK;
}

otcrypto_status_t otcrypto_aes_gcm_encrypt(otcrypto_blinded_key_t *key,
                                           otcrypto_const_byte_buf_t plaintext,
                                           otcrypto_const_word32_buf_t iv,
                                           otcrypto_const_byte_buf_t aad,
                                           otcrypto_aes_gcm_tag_len_t tag_len,
                                           otcrypto_byte_buf_t ciphertext,
                                           otcrypto_word32_buf_t auth_tag) {
  // Check for NULL pointers in input pointers and required-nonzero-length data
  // buffers.
  if (key == NULL || key->keyblob == NULL || iv.data == NULL ||
      auth_tag.data == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Reject an invalid `hw_backed` before any hardware access, so that the
  // sideload slot is cleared only for a hardware-backed key.
  if (launder32(key->config.hw_backed) != kHardenedBoolTrue &&
      launder32(key->config.hw_backed) != kHardenedBoolFalse) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Ensure entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  // Conditionally check for null pointers in data buffers that may be
  // 0-length.
  if ((aad.len != 0 && aad.data == NULL) ||
      (ciphertext.len != 0 && ciphertext.data == NULL) ||
      (plaintext.len != 0 && plaintext.data == NULL)) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Ensure the plaintext and ciphertext lengths match.
  if (launderw(ciphertext.len) != launderw(plaintext.len)) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(ciphertext.len, plaintext.len);

  // Check the tag length.
  HARDENED_TRY(aes_gcm_check_tag_length(auth_tag.len, tag_len));

  // Store the iCache state (on or off) and disable it when it is on.
  hardened_bool_t icache_saved_state;
  HARDENED_TRY(ibex_disable_icache(&icache_saved_state));

  // Clear the hardware on every exit after the `_impl()` call. The exits above
  // return before the AES block or the sideload slot is used.
  hardened_bool_t sideloaded = kHardenedBoolTrue;
  otcrypto_status_t result = aes_gcm_encrypt_impl(
      key, plaintext, iv, aad, ciphertext, auth_tag, &sideloaded);
  status_t cleanup_result = hw_cleanup(sideloaded);

  // Enable the iCache if it was previously enabled.
  ibex_restore_icache(icache_saved_state);

  // On a failed call, return its error (the first one) even if the cleanup
  // failed too.
  HARDENED_TRY(result);
  return cleanup_result;
}

/**
 * Perform the AES-GCM decryption of `otcrypto_aes_gcm_decrypt()`.
 *
 * The caller must check the pointers, the lengths, the tag length, `hw_backed`
 * and the entropy complex, disable the iCache, and run `hw_cleanup()` with
 * `sideloaded` on every exit.
 *
 * @param key Blinded key struct.
 * @param ciphertext Input data.
 * @param iv Initialization vector.
 * @param aad Associated data.
 * @param auth_tag Authentication tag.
 * @param[out] plaintext Output data.
 * @param[out] success Whether the tag is valid.
 * @param[in,out] sideloaded Starts as `kHardenedBoolTrue`; set to
 *   `kHardenedBoolFalse` for a software key.
 * @return Result of the operation.
 */
OT_WARN_UNUSED_RESULT
static otcrypto_status_t aes_gcm_decrypt_impl(
    otcrypto_blinded_key_t *key, otcrypto_const_byte_buf_t ciphertext,
    otcrypto_const_word32_buf_t iv, otcrypto_const_byte_buf_t aad,
    otcrypto_const_word32_buf_t auth_tag, otcrypto_byte_buf_t plaintext,
    hardened_bool_t *success, hardened_bool_t *sideloaded) {
  // Only a software key skips the sideload clear. Decide it before anything
  // can fail.
  if (launder32(key->config.hw_backed) == kHardenedBoolFalse) {
    HARDENED_CHECK_EQ(key->config.hw_backed, kHardenedBoolFalse);
    *sideloaded = kHardenedBoolFalse;
  }

  // Construct the AES key.
  aes_key_t aes_key;
  HARDENED_TRY(aes_gcm_key_construct(key, &aes_key));
  HARDENED_CHECK_EQ(*sideloaded, aes_key.sideload);
  HARDENED_TRY(load_key_if_sideloaded(aes_key));

  // Call the core decryption operation.
  HARDENED_TRY(aes_gcm_decrypt(aes_key, iv.len, iv.data, ciphertext.len,
                               ciphertext.data, aad.len, aad.data, auth_tag.len,
                               auth_tag.data, plaintext.data, success));

  return OTCRYPTO_OK;
}

otcrypto_status_t otcrypto_aes_gcm_decrypt(
    otcrypto_blinded_key_t *key, otcrypto_const_byte_buf_t ciphertext,
    otcrypto_const_word32_buf_t iv, otcrypto_const_byte_buf_t aad,
    otcrypto_aes_gcm_tag_len_t tag_len, otcrypto_const_word32_buf_t auth_tag,
    otcrypto_byte_buf_t plaintext, hardened_bool_t *success) {
  // Check for NULL pointers in input pointers and required-nonzero-length data
  // buffers.
  if (key == NULL || key->keyblob == NULL || iv.data == NULL ||
      auth_tag.data == NULL || success == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }
  *success = kHardenedBoolFalse;

  // Conditionally check for null pointers in data buffers that may be
  // 0-length.
  if ((aad.len != 0 && aad.data == NULL) ||
      (ciphertext.len != 0 && ciphertext.data == NULL) ||
      (plaintext.len != 0 && plaintext.data == NULL)) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Ensure the plaintext and ciphertext lengths match.
  if (launderw(ciphertext.len) != launderw(plaintext.len)) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(ciphertext.len, plaintext.len);

  // Check the tag length.
  HARDENED_TRY(aes_gcm_check_tag_length(auth_tag.len, tag_len));

  // Reject an invalid `hw_backed` before any hardware access, so that the
  // sideload slot is cleared only for a hardware-backed key.
  if (launder32(key->config.hw_backed) != kHardenedBoolTrue &&
      launder32(key->config.hw_backed) != kHardenedBoolFalse) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Ensure entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  // Store the iCache state (on or off) and disable it when it is on.
  hardened_bool_t icache_saved_state;
  HARDENED_TRY(ibex_disable_icache(&icache_saved_state));

  // Clear the hardware on every exit after the `_impl()` call. The exits above
  // return before the AES block or the sideload slot is used.
  hardened_bool_t sideloaded = kHardenedBoolTrue;
  otcrypto_status_t result = aes_gcm_decrypt_impl(
      key, ciphertext, iv, aad, auth_tag, plaintext, success, &sideloaded);
  status_t cleanup_result = hw_cleanup(sideloaded);

  // Enable the iCache if it was previously enabled.
  ibex_restore_icache(icache_saved_state);

  // Never report a valid tag on an error return.
  if (launder32(OT_UNSIGNED(result.value)) != kHardenedBoolTrue ||
      launder32(OT_UNSIGNED(cleanup_result.value)) != kHardenedBoolTrue) {
    *success = kHardenedBoolFalse;
  }

  // On a failed call, return its error (the first one) even if the cleanup
  // failed too.
  HARDENED_TRY(result);

  // If the cleanup failed, also zero the plaintext.
  if (launder32(OT_UNSIGNED(cleanup_result.value)) != kHardenedBoolTrue) {
    if (plaintext.len > 0) {
      memset_explicit(plaintext.data, 0, plaintext.len);
    }
    return cleanup_result;
  }
  HARDENED_CHECK_EQ(cleanup_result.value, kHardenedBoolTrue);
  return OTCRYPTO_OK;
}

/**
 * Perform the AES-GCM initialization of `otcrypto_aes_gcm_encrypt_init()`.
 *
 * The caller must check the pointers, `hw_backed` and the entropy complex,
 * disable the iCache, and run `hw_cleanup()` with `sideloaded` on every exit.
 *
 * @param key Blinded key struct.
 * @param iv Initialization vector.
 * @param[out] ctx Context object for the operation.
 * @param[in,out] sideloaded Starts as `kHardenedBoolTrue`; set to
 *   `kHardenedBoolFalse` for a software key.
 * @return Result of the operation.
 */
OT_WARN_UNUSED_RESULT
static otcrypto_status_t aes_gcm_encrypt_init_impl(
    otcrypto_blinded_key_t *key, otcrypto_const_word32_buf_t iv,
    otcrypto_aes_gcm_context_t *ctx, hardened_bool_t *sideloaded) {
  // Only a software key skips the sideload clear. Decide it before anything
  // can fail.
  if (launder32(key->config.hw_backed) == kHardenedBoolFalse) {
    HARDENED_CHECK_EQ(key->config.hw_backed, kHardenedBoolFalse);
    *sideloaded = kHardenedBoolFalse;
  }

  // Construct the AES key.
  aes_key_t aes_key;
  HARDENED_TRY(aes_gcm_key_construct(key, &aes_key));
  HARDENED_CHECK_EQ(*sideloaded, aes_key.sideload);
  HARDENED_TRY(load_key_if_sideloaded(aes_key));

  // Call the internal init operation.
  aes_gcm_context_t internal_ctx
      __attribute__((cleanup(aes_gcm_context_shred)));
  HARDENED_TRY(aes_gcm_encrypt_init(aes_key, iv.len, iv.data, &internal_ctx));

  // Save the context.
  gcm_context_save(&internal_ctx, ctx);

  return OTCRYPTO_OK;
}

otcrypto_status_t otcrypto_aes_gcm_encrypt_init(
    otcrypto_blinded_key_t *key, otcrypto_const_word32_buf_t iv,
    otcrypto_aes_gcm_context_t *ctx) {
  if (key == NULL || key->keyblob == NULL || iv.data == NULL || ctx == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Reject an invalid `hw_backed` before any hardware access, so that the
  // sideload slot is cleared only for a hardware-backed key.
  if (launder32(key->config.hw_backed) != kHardenedBoolTrue &&
      launder32(key->config.hw_backed) != kHardenedBoolFalse) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Ensure entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  // Store the iCache state (on or off) and disable it when it is on.
  hardened_bool_t icache_saved_state;
  HARDENED_TRY(ibex_disable_icache(&icache_saved_state));

  // Clear the hardware on every exit after the `_impl()` call. The exits above
  // return before the AES block or the sideload slot is used.
  hardened_bool_t sideloaded = kHardenedBoolTrue;
  otcrypto_status_t result =
      aes_gcm_encrypt_init_impl(key, iv, ctx, &sideloaded);
  status_t cleanup_result = hw_cleanup(sideloaded);

  // Enable the iCache if it was previously enabled.
  ibex_restore_icache(icache_saved_state);

  // On a failed call, return its error (the first one) even if the cleanup
  // failed too.
  HARDENED_TRY(result);
  return cleanup_result;
}

/**
 * Perform the AES-GCM initialization of `otcrypto_aes_gcm_decrypt_init()`.
 *
 * The caller must check the pointers, `hw_backed` and the entropy complex,
 * disable the iCache, and run `hw_cleanup()` with `sideloaded` on every exit.
 *
 * @param key Blinded key struct.
 * @param iv Initialization vector.
 * @param[out] ctx Context object for the operation.
 * @param[in,out] sideloaded Starts as `kHardenedBoolTrue`; set to
 *   `kHardenedBoolFalse` for a software key.
 * @return Result of the operation.
 */
OT_WARN_UNUSED_RESULT
static otcrypto_status_t aes_gcm_decrypt_init_impl(
    otcrypto_blinded_key_t *key, otcrypto_const_word32_buf_t iv,
    otcrypto_aes_gcm_context_t *ctx, hardened_bool_t *sideloaded) {
  // Only a software key skips the sideload clear. Decide it before anything
  // can fail.
  if (launder32(key->config.hw_backed) == kHardenedBoolFalse) {
    HARDENED_CHECK_EQ(key->config.hw_backed, kHardenedBoolFalse);
    *sideloaded = kHardenedBoolFalse;
  }

  // Construct the AES key.
  aes_key_t aes_key;
  HARDENED_TRY(aes_gcm_key_construct(key, &aes_key));
  HARDENED_CHECK_EQ(*sideloaded, aes_key.sideload);
  HARDENED_TRY(load_key_if_sideloaded(aes_key));

  // Call the internal init operation.
  aes_gcm_context_t internal_ctx
      __attribute__((cleanup(aes_gcm_context_shred)));
  HARDENED_TRY(aes_gcm_decrypt_init(aes_key, iv.len, iv.data, &internal_ctx));

  // Save the context.
  gcm_context_save(&internal_ctx, ctx);

  return OTCRYPTO_OK;
}

otcrypto_status_t otcrypto_aes_gcm_decrypt_init(
    otcrypto_blinded_key_t *key, otcrypto_const_word32_buf_t iv,
    otcrypto_aes_gcm_context_t *ctx) {
  if (key == NULL || key->keyblob == NULL || iv.data == NULL || ctx == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Reject an invalid `hw_backed` before any hardware access, so that the
  // sideload slot is cleared only for a hardware-backed key.
  if (launder32(key->config.hw_backed) != kHardenedBoolTrue &&
      launder32(key->config.hw_backed) != kHardenedBoolFalse) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Ensure entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  // Store the iCache state (on or off) and disable it when it is on.
  hardened_bool_t icache_saved_state;
  HARDENED_TRY(ibex_disable_icache(&icache_saved_state));

  // Clear the hardware on every exit after the `_impl()` call. The exits above
  // return before the AES block or the sideload slot is used.
  hardened_bool_t sideloaded = kHardenedBoolTrue;
  otcrypto_status_t result =
      aes_gcm_decrypt_init_impl(key, iv, ctx, &sideloaded);
  status_t cleanup_result = hw_cleanup(sideloaded);

  // Enable the iCache if it was previously enabled.
  ibex_restore_icache(icache_saved_state);

  // On a failed call, return its error (the first one) even if the cleanup
  // failed too.
  HARDENED_TRY(result);
  return cleanup_result;
}

/**
 * Perform the AAD update of `otcrypto_aes_gcm_update_aad()`.
 *
 * The caller must check the pointers and the entropy complex, disable the
 * iCache, and run `hw_cleanup()` with `sideloaded` on every exit.
 *
 * @param ctx Context object for the operation.
 * @param aad Associated data (not empty).
 * @param[in,out] sideloaded Starts as `kHardenedBoolTrue`; set to
 *   `kHardenedBoolFalse` for a software key.
 * @return Result of the operation.
 */
OT_WARN_UNUSED_RESULT
static otcrypto_status_t aes_gcm_update_aad_impl(
    otcrypto_aes_gcm_context_t *ctx, otcrypto_const_byte_buf_t aad,
    hardened_bool_t *sideloaded) {
  // Restore the AES-GCM context object and load the key if needed.
  aes_gcm_context_t internal_ctx
      __attribute__((cleanup(aes_gcm_context_shred)));
  gcm_context_restore(ctx, &internal_ctx);
  // Reject an invalid sideload flag. No key is loaded yet, so skip the
  // sideload clear.
  if (launder32(internal_ctx.key.sideload) != kHardenedBoolTrue &&
      launder32(internal_ctx.key.sideload) != kHardenedBoolFalse) {
    *sideloaded = kHardenedBoolFalse;
    return OTCRYPTO_BAD_ARGS;
  }
  // Only a software key skips the sideload clear. Decide it before anything
  // can fail.
  if (launder32(internal_ctx.key.sideload) == kHardenedBoolFalse) {
    HARDENED_CHECK_EQ(internal_ctx.key.sideload, kHardenedBoolFalse);
    *sideloaded = kHardenedBoolFalse;
  }
  HARDENED_CHECK_EQ(*sideloaded, internal_ctx.key.sideload);
  HARDENED_TRY(load_key_if_sideloaded(internal_ctx.key));

  // Call the internal update operation.
  HARDENED_TRY(aes_gcm_update_aad(&internal_ctx, aad.len, aad.data));

  // Save the context.
  gcm_context_save(&internal_ctx, ctx);

  return OTCRYPTO_OK;
}

otcrypto_status_t otcrypto_aes_gcm_update_aad(otcrypto_aes_gcm_context_t *ctx,
                                              otcrypto_const_byte_buf_t aad) {
  if (ctx == NULL || aad.data == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Ensure entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  if (aad.len == 0) {
    // Nothing to do.
    return OTCRYPTO_OK;
  }

  // Store the iCache state (on or off) and disable it when it is on.
  hardened_bool_t icache_saved_state;
  HARDENED_TRY(ibex_disable_icache(&icache_saved_state));

  // Clear the hardware on every exit after the `_impl()` call. The exits above
  // return before the AES block or the sideload slot is used.
  hardened_bool_t sideloaded = kHardenedBoolTrue;
  otcrypto_status_t result = aes_gcm_update_aad_impl(ctx, aad, &sideloaded);
  status_t cleanup_result = hw_cleanup(sideloaded);

  // Enable the iCache if it was previously enabled.
  ibex_restore_icache(icache_saved_state);

  // On a failed call, return its error (the first one) even if the cleanup
  // failed too.
  HARDENED_TRY(result);
  return cleanup_result;
}

/**
 * Perform the data update of `otcrypto_aes_gcm_update_encrypted_data()`.
 *
 * The caller must check the pointers and the entropy complex, disable the
 * iCache, and run `hw_cleanup()` with `sideloaded` on every exit.
 *
 * @param ctx Context object for the operation.
 * @param input Input data (not empty).
 * @param[out] output Output data.
 * @param[out] output_bytes_written Number of bytes written to `output`.
 * @param[in,out] sideloaded Starts as `kHardenedBoolTrue`; set to
 *   `kHardenedBoolFalse` for a software key.
 * @return Result of the operation.
 */
OT_WARN_UNUSED_RESULT
static otcrypto_status_t aes_gcm_update_encrypted_data_impl(
    otcrypto_aes_gcm_context_t *ctx, otcrypto_const_byte_buf_t input,
    otcrypto_byte_buf_t output, size_t *output_bytes_written,
    hardened_bool_t *sideloaded) {
  // Restore the AES-GCM context object and load the key if needed.
  aes_gcm_context_t internal_ctx
      __attribute__((cleanup(aes_gcm_context_shred)));
  gcm_context_restore(ctx, &internal_ctx);
  // Reject an invalid sideload flag. No key is loaded yet, so skip the
  // sideload clear.
  if (launder32(internal_ctx.key.sideload) != kHardenedBoolTrue &&
      launder32(internal_ctx.key.sideload) != kHardenedBoolFalse) {
    *sideloaded = kHardenedBoolFalse;
    return OTCRYPTO_BAD_ARGS;
  }
  // Only a software key skips the sideload clear. Decide it before anything
  // can fail.
  if (launder32(internal_ctx.key.sideload) == kHardenedBoolFalse) {
    HARDENED_CHECK_EQ(internal_ctx.key.sideload, kHardenedBoolFalse);
    *sideloaded = kHardenedBoolFalse;
  }
  HARDENED_CHECK_EQ(*sideloaded, internal_ctx.key.sideload);
  HARDENED_TRY(load_key_if_sideloaded(internal_ctx.key));
  // Remask the key if it is not sideloaded.
  HARDENED_TRY(gcm_remask_key(&internal_ctx));

  // The output buffer must be long enough to hold all full blocks that will
  // exist after `input` is added.
  size_t partial_block_len = internal_ctx.input_len % kAesBlockNumBytes;
  if (input.len > UINT32_MAX - partial_block_len) {
    return OTCRYPTO_BAD_ARGS;
  }
  size_t min_output_blocks =
      (partial_block_len + input.len) / kAesBlockNumBytes;
  size_t min_output_len = min_output_blocks * kAesBlockNumBytes;
  if (output.len < min_output_len) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Call the internal update operation.
  HARDENED_TRY(aes_gcm_update_encrypted_data(
      &internal_ctx, input.len, input.data, output_bytes_written, output.data));

  // Save the context.
  gcm_context_save(&internal_ctx, ctx);

  return OTCRYPTO_OK;
}

otcrypto_status_t otcrypto_aes_gcm_update_encrypted_data(
    otcrypto_aes_gcm_context_t *ctx, otcrypto_const_byte_buf_t input,
    otcrypto_byte_buf_t output, size_t *output_bytes_written) {
  if (ctx == NULL || input.data == NULL || output.data == NULL ||
      output_bytes_written == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }
  *output_bytes_written = 0;

  // Ensure entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  if (input.len == 0) {
    // Nothing to do.
    return OTCRYPTO_OK;
  }

  // Store the iCache state (on or off) and disable it when it is on.
  hardened_bool_t icache_saved_state;
  HARDENED_TRY(ibex_disable_icache(&icache_saved_state));

  // Clear the hardware on every exit after the `_impl()` call. The exits above
  // return before the AES block or the sideload slot is used.
  hardened_bool_t sideloaded = kHardenedBoolTrue;
  otcrypto_status_t result = aes_gcm_update_encrypted_data_impl(
      ctx, input, output, output_bytes_written, &sideloaded);
  status_t cleanup_result = hw_cleanup(sideloaded);

  // Enable the iCache if it was previously enabled.
  ibex_restore_icache(icache_saved_state);

  // On a failed call, return its error (the first one) even if the cleanup
  // failed too.
  HARDENED_TRY(result);
  return cleanup_result;
}

/**
 * Perform the final step of `otcrypto_aes_gcm_encrypt_final()`.
 *
 * The caller must check the arguments and the entropy complex, disable the
 * iCache, and run `hw_cleanup()` with `sideloaded` on every exit.
 *
 * @param ctx Context object for the operation.
 * @param[out] ciphertext Output data.
 * @param[out] ciphertext_bytes_written Number of bytes written to `ciphertext`.
 * @param[out] auth_tag Authentication tag.
 * @param[in,out] sideloaded Starts as `kHardenedBoolTrue`; set to
 *   `kHardenedBoolFalse` for a software key.
 * @return Result of the operation.
 */
OT_WARN_UNUSED_RESULT
static otcrypto_status_t aes_gcm_encrypt_final_impl(
    otcrypto_aes_gcm_context_t *ctx, otcrypto_byte_buf_t ciphertext,
    size_t *ciphertext_bytes_written, otcrypto_word32_buf_t auth_tag,
    hardened_bool_t *sideloaded) {
  // Restore the AES-GCM context object and load the key if needed.
  aes_gcm_context_t internal_ctx
      __attribute__((cleanup(aes_gcm_context_shred)));
  gcm_context_restore(ctx, &internal_ctx);
  // Reject an invalid sideload flag. No key is loaded yet, so skip the
  // sideload clear.
  if (launder32(internal_ctx.key.sideload) != kHardenedBoolTrue &&
      launder32(internal_ctx.key.sideload) != kHardenedBoolFalse) {
    *sideloaded = kHardenedBoolFalse;
    return OTCRYPTO_BAD_ARGS;
  }
  // Only a software key skips the sideload clear. Decide it before anything
  // can fail.
  if (launder32(internal_ctx.key.sideload) == kHardenedBoolFalse) {
    HARDENED_CHECK_EQ(internal_ctx.key.sideload, kHardenedBoolFalse);
    *sideloaded = kHardenedBoolFalse;
  }
  if (launder32(internal_ctx.is_encrypt) != kHardenedBoolTrue) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(internal_ctx.is_encrypt, kHardenedBoolTrue);
  HARDENED_CHECK_EQ(*sideloaded, internal_ctx.key.sideload);
  HARDENED_TRY(load_key_if_sideloaded(internal_ctx.key));
  // Remask the key if it is not sideloaded.
  HARDENED_TRY(gcm_remask_key(&internal_ctx));

  // If the partial block is nonempty, the output must be at least as long as
  // the partial block.
  size_t partial_block_len = internal_ctx.input_len % kAesBlockNumBytes;
  if (ciphertext.len < partial_block_len) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Call the internal final operation.
  HARDENED_TRY(aes_gcm_encrypt_final(&internal_ctx, auth_tag.len, auth_tag.data,
                                     ciphertext_bytes_written,
                                     ciphertext.data));

  // Clear the context.
  hardened_memshred(ctx->data, ARRAYSIZE(ctx->data));

  return OTCRYPTO_OK;
}

otcrypto_status_t otcrypto_aes_gcm_encrypt_final(
    otcrypto_aes_gcm_context_t *ctx, otcrypto_aes_gcm_tag_len_t tag_len,
    otcrypto_byte_buf_t ciphertext, size_t *ciphertext_bytes_written,
    otcrypto_word32_buf_t auth_tag) {
  if (ctx == NULL || ciphertext_bytes_written == NULL ||
      auth_tag.data == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }
  if (ciphertext.len != 0 && ciphertext.data == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }
  *ciphertext_bytes_written = 0;

  // Ensure entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  // Check the tag length.
  HARDENED_TRY(aes_gcm_check_tag_length(auth_tag.len, tag_len));

  // Store the iCache state (on or off) and disable it when it is on.
  hardened_bool_t icache_saved_state;
  HARDENED_TRY(ibex_disable_icache(&icache_saved_state));

  // Clear the hardware on every exit after the `_impl()` call. The exits above
  // return before the AES block or the sideload slot is used.
  hardened_bool_t sideloaded = kHardenedBoolTrue;
  otcrypto_status_t result = aes_gcm_encrypt_final_impl(
      ctx, ciphertext, ciphertext_bytes_written, auth_tag, &sideloaded);
  status_t cleanup_result = hw_cleanup(sideloaded);

  // Enable the iCache if it was previously enabled.
  ibex_restore_icache(icache_saved_state);

  // On a failed call, return its error (the first one) even if the cleanup
  // failed too.
  HARDENED_TRY(result);
  return cleanup_result;
}

/**
 * Perform the final step of `otcrypto_aes_gcm_decrypt_final()`.
 *
 * The caller must check the arguments and the entropy complex, disable the
 * iCache, and run `hw_cleanup()` with `sideloaded` on every exit.
 *
 * @param ctx Context object for the operation.
 * @param auth_tag Authentication tag.
 * @param[out] plaintext Output data.
 * @param[out] plaintext_bytes_written Number of bytes written to `plaintext`.
 * @param[out] success Whether the tag is valid.
 * @param[in,out] sideloaded Starts as `kHardenedBoolTrue`; set to
 *   `kHardenedBoolFalse` for a software key.
 * @return Result of the operation.
 */
OT_WARN_UNUSED_RESULT
static otcrypto_status_t aes_gcm_decrypt_final_impl(
    otcrypto_aes_gcm_context_t *ctx, otcrypto_const_word32_buf_t auth_tag,
    otcrypto_byte_buf_t plaintext, size_t *plaintext_bytes_written,
    hardened_bool_t *success, hardened_bool_t *sideloaded) {
  // Restore the AES-GCM context object and load the key if needed.
  aes_gcm_context_t internal_ctx
      __attribute__((cleanup(aes_gcm_context_shred)));
  gcm_context_restore(ctx, &internal_ctx);
  // Reject an invalid sideload flag. No key is loaded yet, so skip the
  // sideload clear.
  if (launder32(internal_ctx.key.sideload) != kHardenedBoolTrue &&
      launder32(internal_ctx.key.sideload) != kHardenedBoolFalse) {
    *sideloaded = kHardenedBoolFalse;
    return OTCRYPTO_BAD_ARGS;
  }
  // Only a software key skips the sideload clear. Decide it before anything
  // can fail.
  if (launder32(internal_ctx.key.sideload) == kHardenedBoolFalse) {
    HARDENED_CHECK_EQ(internal_ctx.key.sideload, kHardenedBoolFalse);
    *sideloaded = kHardenedBoolFalse;
  }
  if (launder32(internal_ctx.is_encrypt) != kHardenedBoolFalse) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(internal_ctx.is_encrypt, kHardenedBoolFalse);
  HARDENED_CHECK_EQ(*sideloaded, internal_ctx.key.sideload);
  HARDENED_TRY(load_key_if_sideloaded(internal_ctx.key));
  // Remask the key if it is not sideloaded.
  HARDENED_TRY(gcm_remask_key(&internal_ctx));

  // If the partial block is nonempty, the output must be at least as long as
  // the partial block.
  size_t partial_block_len = internal_ctx.input_len % kAesBlockNumBytes;
  if (plaintext.len < partial_block_len) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Call the internal final operation.
  HARDENED_TRY(aes_gcm_decrypt_final(&internal_ctx, auth_tag.len, auth_tag.data,
                                     plaintext_bytes_written, plaintext.data,
                                     success));

  // Clear the context.
  hardened_memshred(ctx->data, ARRAYSIZE(ctx->data));

  return OTCRYPTO_OK;
}

otcrypto_status_t otcrypto_aes_gcm_decrypt_final(
    otcrypto_aes_gcm_context_t *ctx, otcrypto_const_word32_buf_t auth_tag,
    otcrypto_aes_gcm_tag_len_t tag_len, otcrypto_byte_buf_t plaintext,
    size_t *plaintext_bytes_written, hardened_bool_t *success) {
  if (ctx == NULL || plaintext_bytes_written == NULL || auth_tag.data == NULL ||
      success == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }
  *success = kHardenedBoolFalse;
  if (plaintext.len != 0 && plaintext.data == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }
  *plaintext_bytes_written = 0;

  // Entropy complex needs to be initialized for `memshred`.
  HARDENED_TRY(entropy_complex_check());

  // Check the tag length.
  HARDENED_TRY(aes_gcm_check_tag_length(auth_tag.len, tag_len));

  // Store the iCache state (on or off) and disable it when it is on.
  hardened_bool_t icache_saved_state;
  HARDENED_TRY(ibex_disable_icache(&icache_saved_state));

  // Clear the hardware on every exit after the `_impl()` call. The exits above
  // return before the AES block or the sideload slot is used.
  hardened_bool_t sideloaded = kHardenedBoolTrue;
  otcrypto_status_t result = aes_gcm_decrypt_final_impl(
      ctx, auth_tag, plaintext, plaintext_bytes_written, success, &sideloaded);
  status_t cleanup_result = hw_cleanup(sideloaded);

  // Enable the iCache if it was previously enabled.
  ibex_restore_icache(icache_saved_state);

  // Never report a valid tag on an error return.
  if (launder32(OT_UNSIGNED(result.value)) != kHardenedBoolTrue ||
      launder32(OT_UNSIGNED(cleanup_result.value)) != kHardenedBoolTrue) {
    *success = kHardenedBoolFalse;
  }

  // On a failed call, return its error (the first one) even if the cleanup
  // failed too.
  HARDENED_TRY(result);

  // If the cleanup failed, also zero the plaintext.
  if (launder32(OT_UNSIGNED(cleanup_result.value)) != kHardenedBoolTrue) {
    if (*plaintext_bytes_written > 0) {
      memset_explicit(plaintext.data, 0, *plaintext_bytes_written);
    }
    *plaintext_bytes_written = 0;
    return cleanup_result;
  }
  HARDENED_CHECK_EQ(cleanup_result.value, kHardenedBoolTrue);
  return OTCRYPTO_OK;
}
