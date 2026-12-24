// Copyright lowRISC contributors (OpenTitan project).
// Copyright zeroRISC Inc.
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

#include "sw/device/lib/crypto/include/rsa.h"

#include <stdbool.h>

#include "sw/device/lib/base/hardened_memory.h"
#include "sw/device/lib/base/math.h"
#include "sw/device/lib/crypto/drivers/acc.h"
#include "sw/device/lib/crypto/drivers/entropy.h"
#include "sw/device/lib/crypto/impl/integrity.h"
#include "sw/device/lib/crypto/impl/rsa/rsa_datatypes.h"
#include "sw/device/lib/crypto/impl/rsa/rsa_encryption.h"
#include "sw/device/lib/crypto/impl/rsa/rsa_keygen.h"
#include "sw/device/lib/crypto/impl/rsa/rsa_signature.h"
#include "sw/device/lib/crypto/impl/status.h"
#include "sw/device/lib/crypto/include/datatypes.h"

// Module ID for status codes.
#define MODULE_ID MAKE_MODULE_ID('r', 's', 'a')

static_assert(kOtcryptoRsa2048PublicKeyBytes == sizeof(rsa_2048_public_key_t),
              "RSA-2048 public key size mismatch.");
static_assert(kOtcryptoRsa3072PublicKeyBytes == sizeof(rsa_3072_public_key_t),
              "RSA-3072 public key size mismatch.");
static_assert(kOtcryptoRsa4096PublicKeyBytes == sizeof(rsa_4096_public_key_t),
              "RSA-4096 public key size mismatch.");
static_assert(kOtcryptoRsa2048PrivateKeyBytes == sizeof(rsa_2048_int_t),
              "RSA-2048 private key size mismatch.");
static_assert(kOtcryptoRsa3072PrivateKeyBytes == sizeof(rsa_3072_int_t),
              "RSA-3072 private key size mismatch.");
static_assert(kOtcryptoRsa4096PrivateKeyBytes == sizeof(rsa_4096_int_t),
              "RSA-4096 private key size mismatch.");
static_assert(kOtcryptoRsa2048PrivateKeyblobBytes ==
                  sizeof(rsa_2048_private_key_t),
              "RSA-2048 keyblob size mismatch.");
static_assert(kOtcryptoRsa3072PrivateKeyblobBytes ==
                  sizeof(rsa_3072_private_key_t),
              "RSA-3072 keyblob size mismatch.");
static_assert(kOtcryptoRsa4096PrivateKeyblobBytes ==
                  sizeof(rsa_4096_private_key_t),
              "RSA-4096 keyblob size mismatch.");

otcrypto_status_t otcrypto_rsa_keygen(otcrypto_rsa_size_t size,
                                      otcrypto_unblinded_key_t *public_key,
                                      otcrypto_blinded_key_t *private_key) {
  otcrypto_session_token_t session_token = 0;
  HARDENED_TRY(otcrypto_rsa_keygen_async_start(size, &session_token));
  ACC_WIPE_IF_ERROR(acc_busy_wait_for_done());
  return otcrypto_rsa_keygen_async_finalize(session_token, public_key,
                                            private_key);
}

static inline bool is_even(uint32_t v) { return (v & 1) == 0; }

/**
 * Check if a key mode is intended for RSA.
 *
 * @param mode Mode to check.
 * @return OK if the mode is for RSA, OTCRYPTO_BAD_ARGS otherwise.
 */
OT_WARN_UNUSED_RESULT
static status_t rsa_mode_check(const otcrypto_key_mode_t mode) {
  switch (mode) {
    case kOtcryptoKeyModeRsaSignPkcs:
      return OTCRYPTO_OK;
    case kOtcryptoKeyModeRsaSignPss:
      return OTCRYPTO_OK;
    case kOtcryptoKeyModeRsaEncryptOaep:
      return OTCRYPTO_OK;
    default:
      return OTCRYPTO_BAD_ARGS;
  }

  // Should be unreachable.
  HARDENED_TRAP();
  return OTCRYPTO_FATAL_ERR;
}

/**
 * Infer the RSA key size from the length of the public key.
 *
 * @param public_key Public key.
 * @param[out] key_size RSA key size.
 * @return OK if the key is valid, OTCRYPTO_BAD_ARGS otherwise.
 */
OT_WARN_UNUSED_RESULT
static status_t rsa_size_from_public_key(
    const otcrypto_unblinded_key_t *public_key, otcrypto_rsa_size_t *key_size) {
  switch (launder32(public_key->key_length)) {
    case kOtcryptoRsa2048PublicKeyBytes:
      HARDENED_CHECK_EQ(public_key->key_length, kOtcryptoRsa2048PublicKeyBytes);
      *key_size = kOtcryptoRsaSize2048;
      return OTCRYPTO_OK;
    case kOtcryptoRsa3072PublicKeyBytes:
      HARDENED_CHECK_EQ(public_key->key_length, kOtcryptoRsa3072PublicKeyBytes);
      *key_size = kOtcryptoRsaSize3072;
      return OTCRYPTO_OK;
    case kOtcryptoRsa4096PublicKeyBytes:
      HARDENED_CHECK_EQ(public_key->key_length, kOtcryptoRsa4096PublicKeyBytes);
      *key_size = kOtcryptoRsaSize4096;
      return OTCRYPTO_OK;
    default:
      // No matches.
      return OTCRYPTO_BAD_ARGS;
  }

  // Should be unreachable.
  HARDENED_TRAP();
  return OTCRYPTO_FATAL_ERR;
}

/**
 * Infer the RSA key size from the length of the private key.
 *
 * @param private_key Private key.
 * @param[out] key_size RSA key size.
 * @return OK if the key is valid, OTCRYPTO_BAD_ARGS otherwise.
 */
OT_WARN_UNUSED_RESULT
static status_t rsa_size_from_private_key(
    const otcrypto_blinded_key_t *private_key, otcrypto_rsa_size_t *key_size) {
  switch (launder32(private_key->config.key_length)) {
    case kOtcryptoRsa2048PrivateKeyBytes:
      HARDENED_CHECK_EQ(private_key->config.key_length,
                        kOtcryptoRsa2048PrivateKeyBytes);
      *key_size = kOtcryptoRsaSize2048;
      return OTCRYPTO_OK;
    case kOtcryptoRsa3072PrivateKeyBytes:
      HARDENED_CHECK_EQ(private_key->config.key_length,
                        kOtcryptoRsa3072PrivateKeyBytes);
      *key_size = kOtcryptoRsaSize3072;
      return OTCRYPTO_OK;
    case kOtcryptoRsa4096PrivateKeyBytes:
      HARDENED_CHECK_EQ(private_key->config.key_length,
                        kOtcryptoRsa4096PrivateKeyBytes);
      *key_size = kOtcryptoRsaSize4096;
      return OTCRYPTO_OK;
    default:
      // No matches.
      return OTCRYPTO_BAD_ARGS;
  }

  // Should be unreachable.
  HARDENED_TRAP();
  return OTCRYPTO_FATAL_ERR;
}

/**
 * Basic structural validity checks for RSA public key buffers.
 *
 * Checks for NULL pointers or invalid key modes. Does not verify checksums
 * or actual key data requirements because this routine is used for keygen as
 * well as other operations, when the key data is not yet populated.
 *
 * @param public_key Key to check.
 * @return OK if the key is valid, OTCRYPTO_BAD_ARGS otherwise.
 */
OT_WARN_UNUSED_RESULT
static status_t public_key_structural_check(
    const otcrypto_unblinded_key_t *public_key) {
  // Check that the key mode is a valid RSA mode.
  return rsa_mode_check(public_key->key_mode);
}

otcrypto_status_t otcrypto_rsa_keygen_async_start(
    otcrypto_rsa_size_t size, otcrypto_session_token_t *session_token) {
  if (session_token == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Check that the entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  switch (size) {
    case kOtcryptoRsaSize2048:
      return rsa_keygen_2048_start(session_token);
    case kOtcryptoRsaSize3072:
      return rsa_keygen_3072_start(session_token);
    case kOtcryptoRsaSize4096:
      return rsa_keygen_4096_start(session_token);
    default:
      return OTCRYPTO_BAD_ARGS;
  }

  // Should be unreachable.
  HARDENED_TRAP();
  return OTCRYPTO_FATAL_ERR;
}

otcrypto_status_t otcrypto_rsa_public_key_construct(
    otcrypto_rsa_size_t size, otcrypto_const_word32_buf_t modulus,
    uint32_t exponent, otcrypto_unblinded_key_t *public_key) {
  if (modulus.data == NULL || public_key == NULL || public_key->key == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }
  // Entropy complex must be initialized for `hardened_memcpy`.
  HARDENED_TRY(entropy_complex_check());

  // Check that the key mode is a valid RSA mode.
  HARDENED_TRY(rsa_mode_check(public_key->key_mode));

  switch (size) {
    case kOtcryptoRsaSize2048: {
      if (public_key->key_length != sizeof(rsa_2048_public_key_t) ||
          modulus.len != kRsa2048NumWords || is_even(modulus.data[0]) ||
          (modulus.data[kRsa2048NumWords - 1] >> 31) != 1) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_2048_public_key_t *pk = (rsa_2048_public_key_t *)public_key->key;
      pk->e = exponent;
      hardened_memcpy(pk->n.data, modulus.data, modulus.len);
      break;
    }
    case kOtcryptoRsaSize3072: {
      if (public_key->key_length != sizeof(rsa_3072_public_key_t) ||
          modulus.len != kRsa3072NumWords || is_even(modulus.data[0]) ||
          (modulus.data[kRsa3072NumWords - 1] >> 31) != 1) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_3072_public_key_t *pk = (rsa_3072_public_key_t *)public_key->key;
      pk->e = exponent;
      hardened_memcpy(pk->n.data, modulus.data, modulus.len);
      break;
    }
    case kOtcryptoRsaSize4096: {
      if (public_key->key_length != sizeof(rsa_4096_public_key_t) ||
          modulus.len != kRsa4096NumWords || is_even(modulus.data[0]) ||
          (modulus.data[kRsa4096NumWords - 1] >> 31) != 1) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_4096_public_key_t *pk = (rsa_4096_public_key_t *)public_key->key;
      pk->e = exponent;
      hardened_memcpy(pk->n.data, modulus.data, modulus.len);
      break;
    }
    default:
      return OTCRYPTO_BAD_ARGS;
  }

  public_key->checksum = integrity_unblinded_checksum(public_key);
  return OTCRYPTO_OK;
}

otcrypto_status_t otcrypto_rsa_public_key_deconstruct(
    otcrypto_unblinded_key_t *public_key, otcrypto_word32_buf_t modulus,
    uint32_t *exponent) {
  if (public_key == NULL || public_key->key == NULL || modulus.data == NULL ||
      exponent == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }
  // Entropy complex must be initialized for `hardened_memcpy`.
  HARDENED_TRY(entropy_complex_check());

  // Infer the RSA size from the public key modulus.
  otcrypto_rsa_size_t size;
  HARDENED_TRY(rsa_size_from_public_key(public_key, &size));

  // Check the caller-provided public key buffer.
  HARDENED_TRY(public_key_structural_check(public_key));

  // Extract the values of n and e based on the inferred size.
  // Note that we use `hardened_memcpy` as adefense against fault injection, as
  // faulting RSA public keys to weak moduli is often quite easy.
  switch (size) {
    case kOtcryptoRsaSize2048: {
      if (modulus.len != kRsa2048NumWords) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_2048_public_key_t *pk = (rsa_2048_public_key_t *)public_key->key;
      *exponent = pk->e;
      hardened_memcpy(modulus.data, pk->n.data, kRsa2048NumWords);
      return OTCRYPTO_OK;
    }
    case kOtcryptoRsaSize3072: {
      if (modulus.len != kRsa3072NumWords) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_3072_public_key_t *pk = (rsa_3072_public_key_t *)public_key->key;
      *exponent = pk->e;
      modulus.len = kRsa3072NumWords;
      hardened_memcpy(modulus.data, pk->n.data, kRsa3072NumWords);
      return OTCRYPTO_OK;
    }
    case kOtcryptoRsaSize4096: {
      if (modulus.len != kRsa4096NumWords) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_4096_public_key_t *pk = (rsa_4096_public_key_t *)public_key->key;
      *exponent = pk->e;
      modulus.len = kRsa4096NumWords;
      hardened_memcpy(modulus.data, pk->n.data, kRsa4096NumWords);
      return OTCRYPTO_OK;
    }
    default: {
      // Invalid key size. Since the size was inferred, should be unreachable.
      HARDENED_TRAP();
      return OTCRYPTO_FATAL_ERR;
    }
  }

  // Should be unreachable.
  HARDENED_TRAP();
  return OTCRYPTO_FATAL_ERR;
}

/**
 * Basic structural validity checks for RSA private key buffers.
 *
 * Checks for bad length, invalid key modes, or an unsupported configuration.
 * Does not verify checksums or actual key data requirements because this
 * routine is used for keygen as well as other operations, when the key data is
 * not yet populated.
 *
 * @param size RSA size parameter.
 * @param private_key Key to check.
 * @return OK if the key is valid, OTCRYPTO_BAD_ARGS otherwise.
 */
OT_WARN_UNUSED_RESULT
static status_t private_key_structural_check(
    const otcrypto_rsa_size_t size, const otcrypto_blinded_key_t *private_key) {
  // Check that the key mode is a valid RSA mode.
  HARDENED_TRY(rsa_mode_check(private_key->config.key_mode));

  // Sideloaded keys are not supported for RSA.
  if (private_key->config.hw_backed != kHardenedBoolFalse) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Check the lengths against the RSA size.
  size_t key_length = 0;
  size_t keyblob_length = 0;
  switch (launder32(size)) {
    case kOtcryptoRsaSize2048:
      HARDENED_CHECK_EQ(size, kOtcryptoRsaSize2048);
      key_length = kOtcryptoRsa2048PrivateKeyBytes;
      keyblob_length = kOtcryptoRsa2048PrivateKeyblobBytes;
      break;
    case kOtcryptoRsaSize3072:
      HARDENED_CHECK_EQ(size, kOtcryptoRsaSize3072);
      key_length = kOtcryptoRsa3072PrivateKeyBytes;
      keyblob_length = kOtcryptoRsa3072PrivateKeyblobBytes;
      break;
    case kOtcryptoRsaSize4096:
      HARDENED_CHECK_EQ(size, kOtcryptoRsaSize4096);
      key_length = kOtcryptoRsa4096PrivateKeyBytes;
      keyblob_length = kOtcryptoRsa4096PrivateKeyblobBytes;
      break;
    default:
      return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_NE(launderw(key_length), 0);
  HARDENED_CHECK_NE(launderw(keyblob_length), 0);

  if (private_key->config.key_length != key_length ||
      private_key->keyblob_length != keyblob_length) {
    return OTCRYPTO_BAD_ARGS;
  }

  return OTCRYPTO_OK;
}

otcrypto_status_t otcrypto_rsa_private_key_construct(
    otcrypto_rsa_size_t size, otcrypto_const_word32_buf_t p,
    otcrypto_const_word32_buf_t q, otcrypto_const_word32_buf_t d_p,
    otcrypto_const_word32_buf_t d_q, otcrypto_const_word32_buf_t i_q,
    otcrypto_blinded_key_t *private_key) {
  if (p.data == NULL || q.data == NULL || d_p.data == NULL ||
      d_q.data == NULL || i_q.data == NULL || private_key == NULL ||
      private_key->keyblob == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }
  // Entropy complex must be initialized for `hardened_memcpy`.
  HARDENED_TRY(entropy_complex_check());

  // Check that the key mode is a valid RSA mode.
  HARDENED_TRY(rsa_mode_check(private_key->config.key_mode));

  // Ensure that the cofactors, private exponent components, and CRT coefficient
  // are all the proper length with respect to each other.
  if (p.len != q.len || d_p.len != p.len || d_q.len != q.len ||
      i_q.len != p.len) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Check the mode and lengths for the private key.
  HARDENED_TRY(private_key_structural_check(size, private_key));

  // Randomize the keyblob.
  hardened_memshred(private_key->keyblob,
                    ceil_div(private_key->keyblob_length, sizeof(uint32_t)));

  switch (size) {
    case kOtcryptoRsaSize2048: {
      if (private_key->keyblob_length != sizeof(rsa_2048_private_key_t) ||
          p.len != kRsa2048NumWords / 2 || is_even(p.data[0]) ||
          is_even(q.data[0]) || (p.data[kRsa2048NumWords / 2 - 1] >> 31) != 1 ||
          (q.data[kRsa2048NumWords / 2 - 1] >> 31) != 1) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_2048_private_key_t *sk =
          (rsa_2048_private_key_t *)private_key->keyblob;
      hardened_memcpy(sk->p.data, p.data, p.len);
      hardened_memcpy(sk->q.data, q.data, q.len);
      hardened_memcpy(sk->d_p.data, d_p.data, d_p.len);
      hardened_memcpy(sk->d_q.data, d_q.data, d_q.len);
      hardened_memcpy(sk->i_q.data, i_q.data, i_q.len);
      break;
    }
    case kOtcryptoRsaSize3072: {
      if (private_key->keyblob_length != sizeof(rsa_3072_private_key_t) ||
          p.len != kRsa3072NumWords / 2 || is_even(p.data[0]) ||
          is_even(q.data[0]) || (p.data[kRsa3072NumWords / 2 - 1] >> 31) != 1 ||
          (q.data[kRsa3072NumWords / 2 - 1] >> 31) != 1) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_3072_private_key_t *sk =
          (rsa_3072_private_key_t *)private_key->keyblob;
      hardened_memcpy(sk->p.data, p.data, p.len);
      hardened_memcpy(sk->q.data, q.data, q.len);
      hardened_memcpy(sk->d_p.data, d_p.data, d_p.len);
      hardened_memcpy(sk->d_q.data, d_q.data, d_q.len);
      hardened_memcpy(sk->i_q.data, i_q.data, i_q.len);
      break;
    }
    case kOtcryptoRsaSize4096: {
      if (private_key->keyblob_length != sizeof(rsa_4096_private_key_t) ||
          p.len != kRsa4096NumWords / 2 || is_even(p.data[0]) ||
          is_even(q.data[0]) || (p.data[kRsa4096NumWords / 2 - 1] >> 31) != 1 ||
          (q.data[kRsa4096NumWords / 2 - 1] >> 31) != 1) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_4096_private_key_t *sk =
          (rsa_4096_private_key_t *)private_key->keyblob;
      hardened_memcpy(sk->p.data, p.data, p.len);
      hardened_memcpy(sk->q.data, q.data, q.len);
      hardened_memcpy(sk->d_p.data, d_p.data, d_p.len);
      hardened_memcpy(sk->d_q.data, d_q.data, d_q.len);
      hardened_memcpy(sk->i_q.data, i_q.data, i_q.len);
      break;
    }
    default:
      return OTCRYPTO_BAD_ARGS;
  }

  private_key->checksum = integrity_blinded_checksum(private_key);
  return OTCRYPTO_OK;
}

otcrypto_status_t otcrypto_rsa_private_key_construct_and_check(
    otcrypto_const_word32_buf_t p, otcrypto_const_word32_buf_t q,
    otcrypto_const_word32_buf_t d_p, otcrypto_const_word32_buf_t d_q,
    otcrypto_const_word32_buf_t i_q, const otcrypto_unblinded_key_t *public_key,
    otcrypto_blinded_key_t *private_key, hardened_bool_t *key_valid) {
  otcrypto_session_token_t session_token = 0;
  HARDENED_TRY(otcrypto_rsa_private_key_construct_and_check_async_start(
      p, q, d_p, d_q, i_q, public_key, private_key, key_valid, &session_token));
  ACC_WIPE_IF_ERROR(acc_busy_wait_for_done());
  return otcrypto_rsa_private_key_construct_and_check_async_finalize(
      public_key, session_token, private_key, key_valid);
}

otcrypto_status_t otcrypto_rsa_private_key_construct_and_check_async_start(
    otcrypto_const_word32_buf_t p, otcrypto_const_word32_buf_t q,
    otcrypto_const_word32_buf_t d_p, otcrypto_const_word32_buf_t d_q,
    otcrypto_const_word32_buf_t i_q, const otcrypto_unblinded_key_t *public_key,
    otcrypto_blinded_key_t *private_key, hardened_bool_t *key_valid,
    otcrypto_session_token_t *session_token) {
  if (key_valid == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }
  // Defensively mark the private key as invalid to start.
  *key_valid = kHardenedBoolFalse;

  if (public_key == NULL || public_key->key == NULL || session_token == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Infer size of key from provided public key.
  otcrypto_rsa_size_t size;
  HARDENED_TRY(rsa_size_from_public_key(public_key, &size));

  // Construct a copy of the private key from the provided parameters.
  HARDENED_TRY(otcrypto_rsa_private_key_construct(size, p, q, d_p, d_q, i_q,
                                                  private_key));

  // Perform the correct private key check based on parameters.
  switch (size) {
    case kOtcryptoRsaSize2048: {
      if (private_key->keyblob_length != sizeof(rsa_2048_private_key_t) ||
          p.len != kRsa2048NumWords / 2) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_2048_public_key_t *pk = (rsa_2048_public_key_t *)public_key->key;
      rsa_2048_private_key_t *sk =
          (rsa_2048_private_key_t *)private_key->keyblob;
      return rsa_key_check_2048_start(pk, sk, session_token);
    }
    case kOtcryptoRsaSize3072: {
      if (private_key->keyblob_length != sizeof(rsa_3072_private_key_t) ||
          p.len != kRsa3072NumWords / 2) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_3072_public_key_t *pk = (rsa_3072_public_key_t *)public_key->key;
      rsa_3072_private_key_t *sk =
          (rsa_3072_private_key_t *)private_key->keyblob;
      return rsa_key_check_3072_start(pk, sk, session_token);
    }
    case kOtcryptoRsaSize4096: {
      if (private_key->keyblob_length != sizeof(rsa_4096_private_key_t) ||
          p.len != kRsa4096NumWords / 2) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_4096_public_key_t *pk = (rsa_4096_public_key_t *)public_key->key;
      rsa_4096_private_key_t *sk =
          (rsa_4096_private_key_t *)private_key->keyblob;
      return rsa_key_check_4096_start(pk, sk, session_token);
    }
    default:
      // Invalid key size. Since the size was inferred, should be unreachable.
      HARDENED_TRAP();
      return OTCRYPTO_FATAL_ERR;
  }

  // Should be unreachable.
  HARDENED_TRAP();
  return OTCRYPTO_FATAL_ERR;
}

otcrypto_status_t otcrypto_rsa_private_key_construct_and_check_async_finalize(
    const otcrypto_unblinded_key_t *public_key,
    otcrypto_session_token_t session_token, otcrypto_blinded_key_t *private_key,
    hardened_bool_t *key_valid) {
  if (public_key == NULL || public_key->key == NULL || private_key == NULL ||
      key_valid == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Infer size of key from provided public key.
  otcrypto_rsa_size_t size;
  HARDENED_TRY(rsa_size_from_public_key(public_key, &size));

  // Perform the correct private key check based on parameters.
  switch (size) {
    case kOtcryptoRsaSize2048: {
      if (private_key->keyblob_length != sizeof(rsa_2048_private_key_t)) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_2048_public_key_t *pk = (rsa_2048_public_key_t *)public_key->key;
      return rsa_key_check_2048_finalize(pk, session_token, key_valid);
    }
    case kOtcryptoRsaSize3072: {
      if (private_key->keyblob_length != sizeof(rsa_3072_private_key_t)) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_3072_public_key_t *pk = (rsa_3072_public_key_t *)public_key->key;
      return rsa_key_check_3072_finalize(pk, session_token, key_valid);
    }
    case kOtcryptoRsaSize4096: {
      if (private_key->keyblob_length != sizeof(rsa_4096_private_key_t)) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_4096_public_key_t *pk = (rsa_4096_public_key_t *)public_key->key;
      return rsa_key_check_4096_finalize(pk, session_token, key_valid);
    }
    default:
      // Invalid key size. Since the size was inferred, should be unreachable.
      HARDENED_TRAP();
      return OTCRYPTO_FATAL_ERR;
  }

  // Should be unreachable.
  HARDENED_TRAP();
  return OTCRYPTO_FATAL_ERR;
}

otcrypto_status_t otcrypto_rsa_private_key_deconstruct(
    otcrypto_blinded_key_t *private_key, otcrypto_word32_buf_t p,
    otcrypto_word32_buf_t q, otcrypto_word32_buf_t d_p,
    otcrypto_word32_buf_t d_q, otcrypto_word32_buf_t i_q) {
  if (private_key == NULL || private_key->keyblob == NULL || p.data == NULL ||
      q.data == NULL || d_p.data == NULL || d_q.data == NULL ||
      i_q.data == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }
  // Entropy complex must be initialized for `hardened_memcpy`.
  HARDENED_TRY(entropy_complex_check());

  // Check that the key is exportable.
  if (launder32(private_key->config.exportable) != kHardenedBoolTrue) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(private_key->config.exportable, kHardenedBoolTrue);

  // Infer the RSA size from the public key modulus.
  otcrypto_rsa_size_t size;
  HARDENED_TRY(rsa_size_from_private_key(private_key, &size));

  // Ensure that the cofactors, private exponent components, and CRT coefficient
  // are all the proper length with respect to each other.
  if (p.len != q.len || d_p.len != p.len || d_q.len != q.len ||
      i_q.len != p.len) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Check the caller-provided private key buffer.
  HARDENED_TRY(private_key_structural_check(size, private_key));

  // Extract the values of p, q, d_p, d_q, and i_q based on the inferred size.
  switch (size) {
    case kOtcryptoRsaSize2048: {
      if (p.len != kRsa2048NumWords / 2) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_2048_private_key_t *sk =
          (rsa_2048_private_key_t *)private_key->keyblob;
      hardened_memcpy(p.data, sk->p.data, p.len);
      hardened_memcpy(q.data, sk->q.data, q.len);
      hardened_memcpy(d_p.data, sk->d_p.data, d_p.len);
      hardened_memcpy(d_q.data, sk->d_q.data, d_q.len);
      hardened_memcpy(i_q.data, sk->i_q.data, i_q.len);
      return OTCRYPTO_OK;
    }
    case kOtcryptoRsaSize3072: {
      if (p.len != kRsa3072NumWords / 2) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_3072_private_key_t *sk =
          (rsa_3072_private_key_t *)private_key->keyblob;
      hardened_memcpy(p.data, sk->p.data, p.len);
      hardened_memcpy(q.data, sk->q.data, q.len);
      hardened_memcpy(d_p.data, sk->d_p.data, d_p.len);
      hardened_memcpy(d_q.data, sk->d_q.data, d_q.len);
      hardened_memcpy(i_q.data, sk->i_q.data, i_q.len);
      return OTCRYPTO_OK;
    }
    case kOtcryptoRsaSize4096: {
      if (p.len != kRsa4096NumWords / 2) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_4096_private_key_t *sk =
          (rsa_4096_private_key_t *)private_key->keyblob;
      hardened_memcpy(p.data, sk->p.data, p.len);
      hardened_memcpy(q.data, sk->q.data, q.len);
      hardened_memcpy(d_p.data, sk->d_p.data, d_p.len);
      hardened_memcpy(d_q.data, sk->d_q.data, d_q.len);
      hardened_memcpy(i_q.data, sk->i_q.data, i_q.len);
      return OTCRYPTO_OK;
    }
    default: {
      // Invalid key size. Since the size was inferred, should be unreachable.
      HARDENED_TRAP();
      return OTCRYPTO_FATAL_ERR;
    }
  }

  // Should be unreachable.
  HARDENED_TRAP();
  return OTCRYPTO_FATAL_ERR;
}

otcrypto_status_t otcrypto_rsa_keypair_from_cofactor(
    otcrypto_rsa_size_t size, otcrypto_const_word32_buf_t modulus, uint32_t e,
    otcrypto_const_word32_buf_t cofactor_share0,
    otcrypto_const_word32_buf_t cofactor_share1,
    otcrypto_unblinded_key_t *public_key, otcrypto_blinded_key_t *private_key) {
  otcrypto_session_token_t session_token = 0;
  HARDENED_TRY(otcrypto_rsa_keypair_from_cofactor_async_start(
      size, modulus, e, cofactor_share0, cofactor_share1, &session_token));
  ACC_WIPE_IF_ERROR(acc_busy_wait_for_done());
  HARDENED_TRY(otcrypto_rsa_keypair_from_cofactor_async_finalize(
      session_token, public_key, private_key));

  // Entropy complex must be initialized for `hardened_memcpy`.
  HARDENED_TRY(entropy_complex_check());

  // Interpret the recomputed public key. Double-check the lengths to be safe,
  // but they should have been checked above already.
  hardened_bool_t modulus_eq = kHardenedBoolFalse;
  switch (size) {
    case kOtcryptoRsaSize2048: {
      if (public_key->key_length != sizeof(rsa_2048_public_key_t) ||
          modulus.len != kRsa2048NumWords) {
        return OTCRYPTO_RECOV_ERR;
      }
      rsa_2048_public_key_t *pk = (rsa_2048_public_key_t *)public_key->key;
      modulus_eq = hardened_memeq(modulus.data, pk->n.data, modulus.len);
      break;
    }
    case kOtcryptoRsaSize3072: {
      if (public_key->key_length != sizeof(rsa_3072_public_key_t) ||
          modulus.len != kRsa3072NumWords) {
        return OTCRYPTO_RECOV_ERR;
      }
      rsa_3072_public_key_t *pk = (rsa_3072_public_key_t *)public_key->key;
      modulus_eq = hardened_memeq(modulus.data, pk->n.data, modulus.len);
      break;
    }
    case kOtcryptoRsaSize4096: {
      if (public_key->key_length != sizeof(rsa_4096_public_key_t) ||
          modulus.len != kRsa4096NumWords) {
        return OTCRYPTO_RECOV_ERR;
      }
      rsa_4096_public_key_t *pk = (rsa_4096_public_key_t *)public_key->key;
      modulus_eq = hardened_memeq(modulus.data, pk->n.data, modulus.len);
      break;
    }
    default:
      return OTCRYPTO_BAD_ARGS;
  }

  if (modulus_eq != kHardenedBoolTrue) {
    // This likely means that the cofactor/modulus combination was invalid,
    // for example the modulus was not divisible by the cofactor, or the
    // cofactor was too small.
    return OTCRYPTO_BAD_ARGS;
  }
  return OTCRYPTO_OK;
}

otcrypto_status_t otcrypto_rsa_sign(const otcrypto_blinded_key_t *private_key,
                                    const otcrypto_hash_digest_t message_digest,
                                    otcrypto_rsa_padding_t padding_mode,
                                    otcrypto_word32_buf_t signature) {
  otcrypto_session_token_t session_token = 0;
  HARDENED_TRY(otcrypto_rsa_sign_async_start(private_key, message_digest,
                                             padding_mode, &session_token));
  ACC_WIPE_IF_ERROR(acc_busy_wait_for_done());
  return otcrypto_rsa_sign_async_finalize(session_token, signature);
}

/**
 * Ensure that the key mode matches the RSA sign padding mode.
 *
 * Only works for RSA signing keys; do not use with encryption keys.
 *
 * @param key_mode Mode for the RSA key.
 * @param padding_mode RSA signature padding scheme.
 */
OT_WARN_UNUSED_RESULT
static status_t key_mode_padding_check(otcrypto_key_mode_t key_mode,
                                       otcrypto_rsa_padding_t padding_mode) {
  switch (launder32(padding_mode)) {
    case kOtcryptoRsaPaddingPkcs:
      HARDENED_CHECK_EQ(padding_mode, kOtcryptoRsaPaddingPkcs);
      if (launder32(key_mode) != kOtcryptoKeyModeRsaSignPkcs) {
        return OTCRYPTO_BAD_ARGS;
      }
      HARDENED_CHECK_EQ(key_mode, kOtcryptoKeyModeRsaSignPkcs);
      return OTCRYPTO_OK;
    case kOtcryptoRsaPaddingPss:
      HARDENED_CHECK_EQ(padding_mode, kOtcryptoRsaPaddingPss);
      if (launder32(key_mode) != kOtcryptoKeyModeRsaSignPss) {
        return OTCRYPTO_BAD_ARGS;
      }
      HARDENED_CHECK_EQ(key_mode, kOtcryptoKeyModeRsaSignPss);
      return OTCRYPTO_OK;
    default:
      // Invalid padding mode.
      return OTCRYPTO_BAD_ARGS;
  }

  // Should be unreachable.
  HARDENED_TRAP();
  return OTCRYPTO_FATAL_ERR;
}

otcrypto_status_t otcrypto_rsa_verify(
    const otcrypto_unblinded_key_t *public_key,
    const otcrypto_hash_digest_t message_digest,
    otcrypto_rsa_padding_t padding_mode, otcrypto_const_word32_buf_t signature,
    hardened_bool_t *verification_result) {
  if (verification_result == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }
  *verification_result = kHardenedBoolFalse;

  if (public_key == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_TRY(key_mode_padding_check(public_key->key_mode, padding_mode));
  otcrypto_session_token_t session_token = 0;
  HARDENED_TRY(
      otcrypto_rsa_verify_async_start(public_key, signature, &session_token));
  ACC_WIPE_IF_ERROR(acc_busy_wait_for_done());
  return otcrypto_rsa_verify_async_finalize(public_key, message_digest,
                                            padding_mode, session_token,
                                            verification_result);
}

otcrypto_status_t otcrypto_rsa_encrypt(
    const otcrypto_unblinded_key_t *public_key,
    const otcrypto_hash_mode_t hash_mode, otcrypto_const_byte_buf_t message,
    otcrypto_const_byte_buf_t label, otcrypto_word32_buf_t ciphertext) {
  otcrypto_session_token_t session_token = 0;
  HARDENED_TRY(otcrypto_rsa_encrypt_async_start(public_key, hash_mode, message,
                                                label, &session_token));
  ACC_WIPE_IF_ERROR(acc_busy_wait_for_done());
  return otcrypto_rsa_encrypt_async_finalize(public_key, session_token,
                                             ciphertext);
}

otcrypto_status_t otcrypto_rsa_decrypt(
    const otcrypto_blinded_key_t *private_key,
    const otcrypto_hash_mode_t hash_mode,
    otcrypto_const_word32_buf_t ciphertext, otcrypto_const_byte_buf_t label,
    otcrypto_byte_buf_t plaintext, size_t *plaintext_bytelen) {
  otcrypto_session_token_t session_token = 0;
  HARDENED_TRY(otcrypto_rsa_decrypt_async_start(private_key, ciphertext,
                                                &session_token));
  ACC_WIPE_IF_ERROR(acc_busy_wait_for_done());
  return otcrypto_rsa_decrypt_async_finalize(hash_mode, label, session_token,
                                             plaintext, plaintext_bytelen);
}

otcrypto_status_t otcrypto_rsa_keygen_async_finalize(
    otcrypto_session_token_t session_token,
    otcrypto_unblinded_key_t *public_key, otcrypto_blinded_key_t *private_key) {
  // Check for NULL pointers.
  if (public_key == NULL || public_key->key == NULL || private_key == NULL ||
      private_key->keyblob == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Check that the entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  // Infer the RSA size from the public key modulus.
  otcrypto_rsa_size_t size;
  HARDENED_TRY(rsa_size_from_public_key(public_key, &size));

  // Check the caller-provided public key buffer.
  HARDENED_TRY(public_key_structural_check(public_key));

  // Check the caller-provided private key buffer.
  HARDENED_TRY(private_key_structural_check(size, private_key));

  // Randomize the keyblob memory.
  hardened_memshred(private_key->keyblob,
                    ceil_div(private_key->keyblob_length, sizeof(uint32_t)));

  // Call the required finalize() operation.
  switch (size) {
    case kOtcryptoRsaSize2048: {
      // Finalize the keygen operation and retrieve the keys.
      rsa_2048_public_key_t *pk = (rsa_2048_public_key_t *)public_key->key;
      rsa_2048_private_key_t *sk =
          (rsa_2048_private_key_t *)private_key->keyblob;
      HARDENED_TRY(rsa_keygen_2048_finalize(session_token, pk, sk));
      break;
    }
    case kOtcryptoRsaSize3072: {
      // Finalize the keygen operation and retrieve the keys.
      rsa_3072_public_key_t *pk = (rsa_3072_public_key_t *)public_key->key;
      rsa_3072_private_key_t *sk =
          (rsa_3072_private_key_t *)private_key->keyblob;
      HARDENED_TRY(rsa_keygen_3072_finalize(session_token, pk, sk));
      break;
    }
    case kOtcryptoRsaSize4096: {
      // Finalize the keygen operation and retrieve the keys.
      rsa_4096_public_key_t *pk = (rsa_4096_public_key_t *)public_key->key;
      rsa_4096_private_key_t *sk =
          (rsa_4096_private_key_t *)private_key->keyblob;
      HARDENED_TRY(rsa_keygen_4096_finalize(session_token, pk, sk));
      break;
    }
    default:
      // Invalid key size.
      return OTCRYPTO_BAD_ARGS;
  }

  // Construct checksums for the new keys.
  public_key->checksum = integrity_unblinded_checksum(public_key);
  private_key->checksum = integrity_blinded_checksum(private_key);

  return OTCRYPTO_OK;
}

otcrypto_status_t otcrypto_rsa_keypair_from_cofactor_async_start(
    otcrypto_rsa_size_t size, otcrypto_const_word32_buf_t modulus, uint32_t e,
    otcrypto_const_word32_buf_t cofactor_share0,
    otcrypto_const_word32_buf_t cofactor_share1,
    otcrypto_session_token_t *session_token) {
  if (modulus.data == NULL || cofactor_share0.data == NULL ||
      cofactor_share1.data == NULL || session_token == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Entropy complex must be initialized for `hardened_memcpy`.
  HARDENED_TRY(entropy_complex_check());

  // Ensure that the length of the cofactor shares is half the length
  // of the modulus.
  if (cofactor_share0.len != modulus.len / 2 ||
      cofactor_share1.len != modulus.len / 2) {
    return OTCRYPTO_BAD_ARGS;
  }

  switch (size) {
    case kOtcryptoRsaSize2048: {
      if (cofactor_share0.len != sizeof(rsa_2048_short_t) / sizeof(uint32_t) ||
          modulus.len != kRsa2048NumWords || is_even(modulus.data[0]) ||
          (modulus.data[kRsa2048NumWords - 1] >> 31) != 1) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_2048_short_t cf;
      // TODO: RSA keys are currently unblinded, so combine the shares.
      for (size_t i = 0; i < cofactor_share1.len; i++) {
        cf.data[i] = cofactor_share0.data[i] ^ cofactor_share1.data[i];
      }
      rsa_2048_public_key_t pk;
      hardened_memcpy(pk.n.data, modulus.data, modulus.len);
      pk.e = e;
      status_t err =
          rsa_keygen_from_cofactor_2048_start(&pk, &cf, session_token);
      hardened_memshred(cf.data, cofactor_share0.len);
      return err;
    }
    case kOtcryptoRsaSize3072: {
      if (cofactor_share0.len != sizeof(rsa_3072_short_t) / sizeof(uint32_t) ||
          modulus.len != kRsa3072NumWords || is_even(modulus.data[0]) ||
          (modulus.data[kRsa3072NumWords - 1] >> 31) != 1) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_3072_short_t cf;
      // TODO: RSA keys are currently unblinded, so combine the shares.
      for (size_t i = 0; i < cofactor_share1.len; i++) {
        cf.data[i] = cofactor_share0.data[i] ^ cofactor_share1.data[i];
      }
      rsa_3072_public_key_t pk;
      hardened_memcpy(pk.n.data, modulus.data, modulus.len);
      pk.e = e;
      status_t err =
          rsa_keygen_from_cofactor_3072_start(&pk, &cf, session_token);
      hardened_memshred(cf.data, cofactor_share0.len);
      return err;
    }
    case kOtcryptoRsaSize4096: {
      if (cofactor_share0.len != sizeof(rsa_4096_short_t) / sizeof(uint32_t) ||
          modulus.len != kRsa4096NumWords || is_even(modulus.data[0]) ||
          (modulus.data[kRsa4096NumWords - 1] >> 31) != 1) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_4096_short_t cf;
      // TODO: RSA keys are currently unblinded, so combine the shares.
      for (size_t i = 0; i < cofactor_share1.len; i++) {
        cf.data[i] = cofactor_share0.data[i] ^ cofactor_share1.data[i];
      }
      rsa_4096_public_key_t pk;
      hardened_memcpy(pk.n.data, modulus.data, modulus.len);
      pk.e = e;
      status_t err =
          rsa_keygen_from_cofactor_4096_start(&pk, &cf, session_token);
      hardened_memshred(cf.data, cofactor_share0.len);
      return err;
    }
    default:
      return OTCRYPTO_BAD_ARGS;
  }

  // Should be unreachable.
  HARDENED_TRAP();
  return OTCRYPTO_FATAL_ERR;
}

otcrypto_status_t otcrypto_rsa_keypair_from_cofactor_async_finalize(
    otcrypto_session_token_t session_token,
    otcrypto_unblinded_key_t *public_key, otcrypto_blinded_key_t *private_key) {
  // Check for NULL pointers.
  if (public_key == NULL || public_key->key == NULL || private_key == NULL ||
      private_key->keyblob == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Check that the entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  // Infer the RSA size from the public key modulus.
  otcrypto_rsa_size_t size;
  HARDENED_TRY(rsa_size_from_public_key(public_key, &size));

  // Check the caller-provided public key buffer.
  HARDENED_TRY(public_key_structural_check(public_key));

  // Check the caller-provided private key buffer.
  HARDENED_TRY(private_key_structural_check(size, private_key));

  // Randomize the keyblob memory.
  hardened_memshred(private_key->keyblob,
                    ceil_div(private_key->keyblob_length, sizeof(uint32_t)));

  // Call the required finalize() operation.
  switch (size) {
    case kOtcryptoRsaSize2048: {
      rsa_2048_public_key_t *pk = (rsa_2048_public_key_t *)public_key->key;
      rsa_2048_private_key_t *sk =
          (rsa_2048_private_key_t *)private_key->keyblob;
      HARDENED_TRY(
          rsa_keygen_from_cofactor_2048_finalize(session_token, pk, sk));
      break;
    }
    case kOtcryptoRsaSize3072: {
      rsa_3072_public_key_t *pk = (rsa_3072_public_key_t *)public_key->key;
      rsa_3072_private_key_t *sk =
          (rsa_3072_private_key_t *)private_key->keyblob;
      HARDENED_TRY(
          rsa_keygen_from_cofactor_3072_finalize(session_token, pk, sk));
      break;
    }
    case kOtcryptoRsaSize4096: {
      rsa_4096_public_key_t *pk = (rsa_4096_public_key_t *)public_key->key;
      rsa_4096_private_key_t *sk =
          (rsa_4096_private_key_t *)private_key->keyblob;
      HARDENED_TRY(
          rsa_keygen_from_cofactor_4096_finalize(session_token, pk, sk));
      break;
    }
    default:
      // Invalid key size.
      return OTCRYPTO_BAD_ARGS;
  }

  // Construct checksums for the new keys.
  public_key->checksum = integrity_unblinded_checksum(public_key);
  private_key->checksum = integrity_blinded_checksum(private_key);
  return OTCRYPTO_OK;
}

otcrypto_status_t otcrypto_rsa_sign_async_start(
    const otcrypto_blinded_key_t *private_key,
    const otcrypto_hash_digest_t message_digest,
    otcrypto_rsa_padding_t padding_mode,
    otcrypto_session_token_t *session_token) {
  // Check for NULL pointers.
  if (message_digest.data == NULL || private_key == NULL ||
      private_key->keyblob == NULL || session_token == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Check that the entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  // Infer the RSA size from the private key.
  otcrypto_rsa_size_t size;
  HARDENED_TRY(rsa_size_from_private_key(private_key, &size));

  // Check the caller-provided private key buffer.
  HARDENED_TRY(private_key_structural_check(size, private_key));

  // Ensure the key mode matches the padding mode.
  HARDENED_TRY(
      key_mode_padding_check(private_key->config.key_mode, padding_mode));

  // Verify the checksum.
  if (integrity_blinded_key_check(private_key) != kHardenedBoolTrue) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Start the appropriate signature generation routine.
  switch (size) {
    case kOtcryptoRsaSize2048: {
      rsa_2048_private_key_t *sk =
          (rsa_2048_private_key_t *)private_key->keyblob;
      return rsa_signature_generate_2048_start(
          sk, message_digest, (rsa_signature_padding_t)padding_mode,
          session_token);
    }
    case kOtcryptoRsaSize3072: {
      rsa_3072_private_key_t *sk =
          (rsa_3072_private_key_t *)private_key->keyblob;
      return rsa_signature_generate_3072_start(
          sk, message_digest, (rsa_signature_padding_t)padding_mode,
          session_token);
    }
    case kOtcryptoRsaSize4096: {
      rsa_4096_private_key_t *sk =
          (rsa_4096_private_key_t *)private_key->keyblob;
      return rsa_signature_generate_4096_start(
          sk, message_digest, (rsa_signature_padding_t)padding_mode,
          session_token);
    }
    default:
      // Invalid key size. Since the size was inferred, should be unreachable.
      HARDENED_TRAP();
      return OTCRYPTO_FATAL_ERR;
  }

  // Should be unreachable.
  HARDENED_TRAP();
  return OTCRYPTO_FATAL_ERR;
}

otcrypto_status_t otcrypto_rsa_sign_async_finalize(
    otcrypto_session_token_t session_token, otcrypto_word32_buf_t signature) {
  // Check for NULL pointers.
  if (signature.data == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Check that the entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  // Determine the size based on the signature buffer length.
  switch (signature.len) {
    case kRsa2048NumWords:
      return rsa_signature_generate_2048_finalize(
          session_token, (rsa_2048_int_t *)signature.data);
    case kRsa3072NumWords:
      return rsa_signature_generate_3072_finalize(
          session_token, (rsa_3072_int_t *)signature.data);
    case kRsa4096NumWords:
      return rsa_signature_generate_4096_finalize(
          session_token, (rsa_4096_int_t *)signature.data);
    default:
      return OTCRYPTO_BAD_ARGS;
  }

  // Should be unreachable.
  HARDENED_TRAP();
  return OTCRYPTO_FATAL_ERR;
}

otcrypto_status_t otcrypto_rsa_verify_async_start(
    const otcrypto_unblinded_key_t *public_key,
    otcrypto_const_word32_buf_t signature,
    otcrypto_session_token_t *session_token) {
  // Check for NULL pointers.
  if (public_key == NULL || public_key->key == NULL || signature.data == NULL ||
      session_token == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Check that the entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  // Check the caller-provided public key buffer.
  HARDENED_TRY(public_key_structural_check(public_key));

  // Verify the checksum.
  if (integrity_unblinded_key_check(public_key) != kHardenedBoolTrue) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Infer the RSA size from the public key.
  otcrypto_rsa_size_t size;
  HARDENED_TRY(rsa_size_from_public_key(public_key, &size));

  switch (size) {
    case kOtcryptoRsaSize2048: {
      if (signature.len != kRsa2048NumWords) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_2048_public_key_t *pk = (rsa_2048_public_key_t *)public_key->key;
      const rsa_2048_int_t *sig = (const rsa_2048_int_t *)signature.data;
      return rsa_signature_verify_2048_start(pk, sig, session_token);
    }
    case kOtcryptoRsaSize3072: {
      if (signature.len != kRsa3072NumWords) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_3072_public_key_t *pk = (rsa_3072_public_key_t *)public_key->key;
      const rsa_3072_int_t *sig = (const rsa_3072_int_t *)signature.data;
      return rsa_signature_verify_3072_start(pk, sig, session_token);
    }
    case kOtcryptoRsaSize4096: {
      if (signature.len != kRsa4096NumWords) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_4096_public_key_t *pk = (rsa_4096_public_key_t *)public_key->key;
      const rsa_4096_int_t *sig = (const rsa_4096_int_t *)signature.data;
      return rsa_signature_verify_4096_start(pk, sig, session_token);
    }
    default:
      // Invalid key size. Since the size was inferred, should be unreachable.
      HARDENED_TRAP();
      return OTCRYPTO_FATAL_ERR;
  }

  // Should be unreachable.
  HARDENED_TRAP();
  return OTCRYPTO_FATAL_ERR;
}

otcrypto_status_t otcrypto_rsa_verify_async_finalize(
    const otcrypto_unblinded_key_t *public_key,
    const otcrypto_hash_digest_t message_digest,
    otcrypto_rsa_padding_t padding_mode, otcrypto_session_token_t session_token,
    hardened_bool_t *verification_result) {
  if (verification_result == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }
  *verification_result = kHardenedBoolFalse;

  // Check for NULL pointers.
  if (public_key == NULL || public_key->key == NULL ||
      message_digest.data == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Check that the entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  // Ensure the key mode matches the padding mode.
  HARDENED_TRY(key_mode_padding_check(public_key->key_mode, padding_mode));

  // Infer the RSA size from the public key.
  otcrypto_rsa_size_t size;
  HARDENED_TRY(rsa_size_from_public_key(public_key, &size));

  switch (size) {
    case kOtcryptoRsaSize2048: {
      rsa_2048_public_key_t *pk = (rsa_2048_public_key_t *)public_key->key;
      return rsa_signature_verify_2048_finalize(
          pk, message_digest, (rsa_signature_padding_t)padding_mode,
          session_token, verification_result);
    }
    case kOtcryptoRsaSize3072: {
      rsa_3072_public_key_t *pk = (rsa_3072_public_key_t *)public_key->key;
      return rsa_signature_verify_3072_finalize(
          pk, message_digest, (rsa_signature_padding_t)padding_mode,
          session_token, verification_result);
    }
    case kOtcryptoRsaSize4096: {
      rsa_4096_public_key_t *pk = (rsa_4096_public_key_t *)public_key->key;
      return rsa_signature_verify_4096_finalize(
          pk, message_digest, (rsa_signature_padding_t)padding_mode,
          session_token, verification_result);
    }
    default:
      // Invalid key size. Since the size was inferred, should be unreachable.
      HARDENED_TRAP();
      return OTCRYPTO_FATAL_ERR;
  }

  // Should be unreachable.
  HARDENED_TRAP();
  return OTCRYPTO_FATAL_ERR;
}

otcrypto_status_t otcrypto_rsa_encrypt_async_start(
    const otcrypto_unblinded_key_t *public_key,
    const otcrypto_hash_mode_t hash_mode, otcrypto_const_byte_buf_t message,
    otcrypto_const_byte_buf_t label, otcrypto_session_token_t *session_token) {
  // Check for NULL pointers.
  if (public_key == NULL || public_key->key == NULL || session_token == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Check that the entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  if (message.data == NULL && (message.len != 0)) {
    return OTCRYPTO_BAD_ARGS;
  }

  if (label.data == NULL && (label.len != 0)) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Check the caller-provided public key buffer.
  HARDENED_TRY(public_key_structural_check(public_key));

  // Verify the checksum.
  if (integrity_unblinded_key_check(public_key) != kHardenedBoolTrue) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Ensure the key is intended for encryption.
  if (launder32(public_key->key_mode) != kOtcryptoKeyModeRsaEncryptOaep) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(public_key->key_mode, kOtcryptoKeyModeRsaEncryptOaep);

  // Infer the RSA size from the public key.
  otcrypto_rsa_size_t size;
  HARDENED_TRY(rsa_size_from_public_key(public_key, &size));

  switch (launder32(size)) {
    case kOtcryptoRsaSize2048: {
      HARDENED_CHECK_EQ(size, kOtcryptoRsaSize2048);
      HARDENED_CHECK_EQ(public_key->key_length, sizeof(rsa_2048_public_key_t));
      rsa_2048_public_key_t *pk = (rsa_2048_public_key_t *)public_key->key;
      return rsa_encrypt_2048_start(pk, hash_mode, message.data, message.len,
                                    label.data, label.len, session_token);
    }
    case kOtcryptoRsaSize3072: {
      HARDENED_CHECK_EQ(size, kOtcryptoRsaSize3072);
      HARDENED_CHECK_EQ(public_key->key_length, sizeof(rsa_3072_public_key_t));
      rsa_3072_public_key_t *pk = (rsa_3072_public_key_t *)public_key->key;
      return rsa_encrypt_3072_start(pk, hash_mode, message.data, message.len,
                                    label.data, label.len, session_token);
    }
    case kOtcryptoRsaSize4096: {
      HARDENED_CHECK_EQ(size, kOtcryptoRsaSize4096);
      HARDENED_CHECK_EQ(public_key->key_length, sizeof(rsa_4096_public_key_t));
      rsa_4096_public_key_t *pk = (rsa_4096_public_key_t *)public_key->key;
      return rsa_encrypt_4096_start(pk, hash_mode, message.data, message.len,
                                    label.data, label.len, session_token);
    }
    default:
      // Invalid key size. Since the size was inferred, should be unreachable.
      HARDENED_TRAP();
      return OTCRYPTO_FATAL_ERR;
  }

  // Should be unreachable.
  HARDENED_TRAP();
  return OTCRYPTO_FATAL_ERR;
}

otcrypto_status_t otcrypto_rsa_encrypt_async_finalize(
    const otcrypto_unblinded_key_t *public_key,
    otcrypto_session_token_t session_token, otcrypto_word32_buf_t ciphertext) {
  // Check for NULL pointers.
  if (public_key == NULL || public_key->key == NULL ||
      ciphertext.data == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Check that the entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  switch (launder32(ciphertext.len)) {
    case kRsa2048NumWords: {
      HARDENED_CHECK_EQ(ciphertext.len * sizeof(uint32_t),
                        sizeof(rsa_2048_int_t));
      rsa_2048_public_key_t *pk = (rsa_2048_public_key_t *)public_key->key;
      rsa_2048_int_t *ctext = (rsa_2048_int_t *)ciphertext.data;
      return rsa_encrypt_2048_finalize(pk, session_token, ctext);
    }
    case kRsa3072NumWords: {
      HARDENED_CHECK_EQ(ciphertext.len * sizeof(uint32_t),
                        sizeof(rsa_3072_int_t));
      rsa_3072_public_key_t *pk = (rsa_3072_public_key_t *)public_key->key;
      rsa_3072_int_t *ctext = (rsa_3072_int_t *)ciphertext.data;
      return rsa_encrypt_3072_finalize(pk, session_token, ctext);
    }
    case kRsa4096NumWords: {
      HARDENED_CHECK_EQ(ciphertext.len * sizeof(uint32_t),
                        sizeof(rsa_4096_int_t));
      rsa_4096_public_key_t *pk = (rsa_4096_public_key_t *)public_key->key;
      rsa_4096_int_t *ctext = (rsa_4096_int_t *)ciphertext.data;
      return rsa_encrypt_4096_finalize(pk, session_token, ctext);
    }
    default:
      return OTCRYPTO_BAD_ARGS;
  }

  // Should be unreachable.
  HARDENED_TRAP();
  return OTCRYPTO_FATAL_ERR;
}

otcrypto_status_t otcrypto_rsa_decrypt_async_start(
    const otcrypto_blinded_key_t *private_key,
    otcrypto_const_word32_buf_t ciphertext,
    otcrypto_session_token_t *session_token) {
  // Check for NULL pointers.
  if (private_key == NULL || private_key->keyblob == NULL ||
      ciphertext.data == NULL || session_token == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Check that the entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  // Infer the RSA size from the private key.
  otcrypto_rsa_size_t size;
  HARDENED_TRY(rsa_size_from_private_key(private_key, &size));

  // Check the caller-provided private key buffer.
  HARDENED_TRY(private_key_structural_check(size, private_key));

  // Verify the checksum.
  if (integrity_blinded_key_check(private_key) != kHardenedBoolTrue) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Ensure that the key is intended for encryption.
  if (launder32(private_key->config.key_mode) !=
      kOtcryptoKeyModeRsaEncryptOaep) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(private_key->config.key_mode,
                    kOtcryptoKeyModeRsaEncryptOaep);

  // Start the appropriate decryption routine.
  switch (launder32(size)) {
    case kOtcryptoRsaSize2048: {
      HARDENED_CHECK_EQ(size, kOtcryptoRsaSize2048);
      HARDENED_CHECK_EQ(private_key->keyblob_length,
                        sizeof(rsa_2048_private_key_t));
      if (ciphertext.len != kRsa2048NumWords) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_2048_private_key_t *sk =
          (rsa_2048_private_key_t *)private_key->keyblob;
      const rsa_2048_int_t *ctext = (const rsa_2048_int_t *)ciphertext.data;
      return rsa_decrypt_2048_start(sk, ctext, session_token);
    }
    case kOtcryptoRsaSize3072: {
      HARDENED_CHECK_EQ(size, kOtcryptoRsaSize3072);
      HARDENED_CHECK_EQ(private_key->keyblob_length,
                        sizeof(rsa_3072_private_key_t));
      if (ciphertext.len != kRsa3072NumWords) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_3072_private_key_t *sk =
          (rsa_3072_private_key_t *)private_key->keyblob;
      const rsa_3072_int_t *ctext = (const rsa_3072_int_t *)ciphertext.data;
      return rsa_decrypt_3072_start(sk, ctext, session_token);
    }
    case kOtcryptoRsaSize4096: {
      HARDENED_CHECK_EQ(size, kOtcryptoRsaSize4096);
      HARDENED_CHECK_EQ(private_key->keyblob_length,
                        sizeof(rsa_4096_private_key_t));
      if (ciphertext.len != kRsa4096NumWords) {
        return OTCRYPTO_BAD_ARGS;
      }
      rsa_4096_private_key_t *sk =
          (rsa_4096_private_key_t *)private_key->keyblob;
      const rsa_4096_int_t *ctext = (const rsa_4096_int_t *)ciphertext.data;
      return rsa_decrypt_4096_start(sk, ctext, session_token);
    }
    default:
      // Invalid key size. Since the size was inferred, should be unreachable.
      HARDENED_TRAP();
      return OTCRYPTO_FATAL_ERR;
  }

  // Should be unreachable.
  HARDENED_TRAP();
  return OTCRYPTO_FATAL_ERR;
}

otcrypto_status_t otcrypto_rsa_decrypt_async_finalize(
    const otcrypto_hash_mode_t hash_mode, otcrypto_const_byte_buf_t label,
    otcrypto_session_token_t session_token, otcrypto_byte_buf_t plaintext,
    size_t *plaintext_bytelen) {
  if (plaintext.data == NULL || (label.data == NULL && label.len != 0) ||
      plaintext_bytelen == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Check that the entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  // Call the unified `finalize()` operation, which will infer the RSA size
  // from ACC.
  HARDENED_TRY(rsa_decrypt_finalize(hash_mode, label.data, label.len,
                                    plaintext.len, session_token,
                                    plaintext.data, plaintext_bytelen));

  // Consistency check; this should never happen.
  if (launder32(*plaintext_bytelen) > plaintext.len) {
    HARDENED_TRAP();
    return OTCRYPTO_FATAL_ERR;
  }
  HARDENED_CHECK_LE(*plaintext_bytelen, plaintext.len);

  return OTCRYPTO_OK;
}
