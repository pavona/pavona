// Copyright lowRISC contributors (OpenTitan project).
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

#ifndef OPENTITAN_SW_DEVICE_LIB_CRYPTO_IMPL_KEYBLOB_H_
#define OPENTITAN_SW_DEVICE_LIB_CRYPTO_IMPL_KEYBLOB_H_

#ifdef HAS_KEYMGR_DPE
#include "sw/device/lib/crypto/drivers/keymgr_dpe.h"
#else
#include "sw/device/lib/crypto/drivers/keymgr.h"
#endif
#include "sw/device/lib/crypto/impl/status.h"
#include "sw/device/lib/crypto/include/datatypes.h"

#ifdef __cplusplus
extern "C" {
#endif  // __cplusplus

// Masked PQC secret-key blob sizes: the ACC key layout (see mlkem.h/mldsa.h).
enum {
  kMlkem512MaskedKeyblobBytes = 1152 * 2 + 128,
  kMlkem768MaskedKeyblobBytes = 1152 * 3 + 128,
  kMlkem1024MaskedKeyblobBytes = 1152 * 4 + 128,
  kMldsa44MaskedKeyblobBytes = 128 + 4 * 416 + 2 * 8 * 96 + 64,
  kMldsa65MaskedKeyblobBytes = 128 + 6 * 416 + 2 * 11 * 128 + 64,
  kMldsa87MaskedKeyblobBytes = 128 + 8 * 416 + 2 * 15 * 96 + 64,
};

/**
 * Get the word-length of the full blinded keyblob for a given key length.
 *
 * If a key configuration indicating a hardware-backed key is passed, then
 * OTCRYPTO_BAD_ARGS is returned, as the keyblob used for diversification may be
 * arbitrarily large.
 *
 * @param config Key configuration.
 * @param[out] num_words Word-length of the blinded keyblob.
 * @return Result of the operation.
 */
OT_WARN_UNUSED_RESULT
status_t keyblob_num_words(const otcrypto_key_config_t config,
                           size_t *num_words);

/**
 * Get the word-length of a single key share for a given key length.
 *
 * Essentially, this just rounds `config.key_length` up to the next word.
 * The results assume that the key is not hardware-backed, since
 * hardware-backed keys do not have shares within the keyblob.
 *
 * @param config Key configuration.
 * @returns Word-length of one key share (or unblinded key).
 */
size_t keyblob_share_num_words(const otcrypto_key_config_t config);

/**
 * Check that the keyblob length matches expectations from the key config.
 *
 * Returns an OK status if the keyblob length is correct, a BAD_ARGS status
 * otherwise.
 *
 * @param key Blinded key.
 * @returns OK if the keyblob length is correct, BAD_ARGS otherwise.
 */
OT_WARN_UNUSED_RESULT
status_t check_keyblob_length(const otcrypto_blinded_key_t *key);
/**
 * Return pointers to the separate shares within the blinded key.
 *
 * Returns an error if the keyblob length does not match the expectations from
 * the key configuration.
 *
 * @param key Blinded key from which to extract shares.
 * @param[out] share0 Pointer to direct to the first share.
 * @param[out] share1 Pointer to direct to the second share.
 * @return Result of the operation.
 */
OT_WARN_UNUSED_RESULT
status_t keyblob_to_shares(const otcrypto_blinded_key_t *key, uint32_t **share0,
                           uint32_t **share1);

/**
 * Construct a blinded keyblob from the given shares.
 *
 * The size of each share should be at least `key_len` rounded up to the next
 * word (so if `key_len` is 10 bytes, each share should be 3 words or 12
 * bytes). The size of the destination buffer should be sufficient to fit
 * both shares; if `key_len` is 10 bytes, it must have 6 words, even though
 * 20 bytes would technically fit in 5. This is to preserve word-alignment of
 * the shares.
 *
 * @param share0 First share.
 * @param share1 Second share.
 * @param config Key configuration.
 * @param[out] keyblob Destination buffer.
 * @return Result of the operation.
 */
OT_WARN_UNUSED_RESULT
status_t keyblob_from_shares(const uint32_t *share0, const uint32_t *share1,
                             const otcrypto_key_config_t config,
                             uint32_t *keyblob);

/**
 * Construct key manager diversification data from a raw keyblob.
 *
 * The first word is the version and subsequent words are concatenated with the
 * key mode and then hashed (SHA-256) to produce the salt.
 *
 * This hashing step allows for arbitrary keyblob lengths at the cost of
 * reducing the security of key mode domain separation to 128 bits (SHA-256
 * collision resistance).
 *
 * This said, the security level for secure boot is also 128 bits, so an
 * attacker who can break 128-bit security can bypass the kernel and cryptolib
 * entirely, allowing them to pass arbitrary salt values to keymgr regardless.
 *
 * @param keyblob Pointer to the keyblob.
 * @param keyblob_length Length of the keyblob in bytes.
 * @param mode Key mode to use in the diversification.
 * @param[out] diversification Destination key manager diversification struct.
 * @return Result of the operation.
 */
OT_WARN_UNUSED_RESULT
status_t keyblob_buffer_to_keymgr_diversification(
    const uint32_t *keyblob, uint32_t keyblob_length, otcrypto_key_mode_t mode,
    keymgr_diversification_t *diversification);

/**
 * Construct key manager diversification data from a blinded key.
 *
 * The keyblob for a hardware-backed key must be exactly 8 32-bit words long.
 * The first word is the version and subsequent words are the salt. The key
 * mode is appended to the salt to prevent key manager keys being used for
 * different modes.
 *
 * If the key configuration states that the key is not hardware-backed, or if
 * the keyblob is the wrong length, this function will return an error.
 *
 * @param key Blinded key to use.
 * @param[out] diversification Destination key manager diversification struct.
 * @return Result of the operation.
 */
OT_WARN_UNUSED_RESULT
status_t keyblob_to_keymgr_diversification(
    const otcrypto_blinded_key_t *key,
    keymgr_diversification_t *diversification);

/**
 * Checks that the configuration represents a key masked with XOR.
 *
 * Returns false if the key is for an algorithm that uses a different masking
 * method (e.g. arithmetic masking for asymmetric crypto) or if the key is
 * hardware-backed.
 *
 * @param config Key configuration.
 * @return OK if `config` represents an XOR-masked key, BAD_ARGS otherwise.
 */
OT_WARN_UNUSED_RESULT
status_t keyblob_ensure_xor_masked(const otcrypto_key_config_t config);

/**
 * Construct a blinded keyblob from the given key and mask.
 *
 * The size of the key and mask should be `key_len` rounded up to the next
 * word (so if `key_len` is 10 bytes, each share should be 3 words or 12
 * bytes). The size of the destination buffer should be sufficient to fit
 * both shares; if `key_len` is 10 bytes, it must have 6 words, even though
 * 20 bytes would technically fit in 5. This is to preserve word-alignment of
 * the shares.
 *
 * Returns an error if called for an asymmetric key configuration; asymmetric
 * keys are likely to be masked with arithmetic rather than boolean (XOR)
 * schemes, and this function cannot be used for them.
 *
 * @param key Plaintext key.
 * @param mask Blinding value.
 * @param config Key configuration.
 * @param[out] keyblob Destination buffer.
 * @return Result of the operation.
 */
OT_WARN_UNUSED_RESULT
status_t keyblob_from_key_and_mask(const uint32_t *key, const uint32_t *mask,
                                   const otcrypto_key_config_t config,
                                   uint32_t *keyblob);

/**
 * Incorporate a fresh mask into the blinded key.
 *
 * Returns an error if called for an asymmetric key configuration; asymmetric
 * keys are likely to be masked with arithmetic rather than boolean (XOR)
 * schemes, and this function cannot be used for them.
 *
 * The entropy complex should be up and running when this function is called
 * because of its internal use of hardening primitives like `random_order`.
 *
 * @param key Blinded key to re-mask. Modified in-place.
 * @return Result of the operation.
 */
OT_WARN_UNUSED_RESULT
status_t keyblob_remask(otcrypto_blinded_key_t *key);

/**
 * Unmask and return the effective key from blinded key struct.
 *
 * This function should be used only for situations where the underlying
 * implementation does not support shared computations (e.g. HMAC HWIP).
 *
 * `key` must not be NULL and must be large enough to accommodate the unmasked
 * key. This function compares `unmasked_key_len` against the key length implied
 * by `key->config`. `unmasked_key_len` is the length of the unmasked key in
 * words.
 *
 * @param key The input blinded key.
 * @param unmasked_key_len The length of `unmasked_key` in words.
 * @param[out] unmasked_key The computed unmasked key.
 * @return Result of the operation.
 */
OT_WARN_UNUSED_RESULT
status_t keyblob_key_unmask(const otcrypto_blinded_key_t *key,
                            size_t unmasked_key_len, uint32_t *unmasked_key);

/**
 * Calls keymgr to sideload key material into ACC.
 *
 * This routine should only ever be called on hardware-backed keys.
 *
 * @param key Sideloaded key handle.
 * @return OK or error.
 */
OT_WARN_UNUSED_RESULT
status_t keyblob_sideload_key_acc(const otcrypto_blinded_key_t *key);

#ifdef __cplusplus
}  // extern "C"
#endif  // __cplusplus

#endif  // OPENTITAN_SW_DEVICE_LIB_CRYPTO_IMPL_KEYBLOB_H_
