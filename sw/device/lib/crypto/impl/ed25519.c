// Copyright lowRISC contributors (OpenTitan project).
// Copyright zeroRISC Inc.
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

#include "sw/device/lib/crypto/impl/ecc/ed25519.h"

#include "sw/device/lib/base/math.h"
#include "sw/device/lib/crypto/drivers/acc.h"
#include "sw/device/lib/crypto/drivers/entropy.h"
#include "sw/device/lib/crypto/impl/integrity.h"
#include "sw/device/lib/crypto/impl/status.h"
#include "sw/device/lib/crypto/include/datatypes.h"
#include "sw/device/lib/crypto/include/ed25519.h"
#include "sw/device/lib/crypto/include/sha2.h"

// Module ID for status codes.
#define MODULE_ID MAKE_MODULE_ID('e', '2', '5')

otcrypto_status_t otcrypto_ed25519_keygen(
    otcrypto_blinded_key_t *private_key, otcrypto_unblinded_key_t *public_key) {
  (void)private_key;
  (void)public_key;
  return OTCRYPTO_NOT_IMPLEMENTED;
}

otcrypto_status_t otcrypto_ed25519_sign(
    const otcrypto_blinded_key_t *private_key,
    otcrypto_const_byte_buf_t input_message, otcrypto_const_byte_buf_t context,
    otcrypto_eddsa_sign_mode_t sign_mode, otcrypto_word32_buf_t signature) {
  otcrypto_session_token_t session_token = 0;
  HARDENED_TRY(otcrypto_ed25519_sign_async_start(
      private_key, input_message, context, sign_mode, &session_token));
  ACC_WIPE_IF_ERROR(acc_busy_wait_for_done());
  return otcrypto_ed25519_sign_async_finalize(session_token, sign_mode,
                                              signature);
}

otcrypto_status_t otcrypto_ed25519_verify(
    const otcrypto_unblinded_key_t *public_key,
    otcrypto_const_byte_buf_t input_message, otcrypto_const_byte_buf_t context,
    otcrypto_eddsa_sign_mode_t sign_mode, otcrypto_const_word32_buf_t signature,
    hardened_bool_t *verification_result) {
  if (verification_result == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }
  *verification_result = kHardenedBoolFalse;

  otcrypto_session_token_t session_token = 0;
  HARDENED_TRY(otcrypto_ed25519_verify_async_start(public_key, input_message,
                                                   context, sign_mode,
                                                   signature, &session_token));
  ACC_WIPE_IF_ERROR(acc_busy_wait_for_done());
  return otcrypto_ed25519_verify_async_finalize(signature, session_token,
                                                verification_result);
}

otcrypto_status_t otcrypto_ed25519_keygen_async_start(
    const otcrypto_blinded_key_t *private_key,
    otcrypto_session_token_t *session_token) {
  (void)private_key;
  (void)session_token;
  return OTCRYPTO_NOT_IMPLEMENTED;
}

otcrypto_status_t otcrypto_ed25519_keygen_async_finalize(
    otcrypto_session_token_t session_token, otcrypto_blinded_key_t *private_key,
    otcrypto_unblinded_key_t *public_key) {
  (void)session_token;
  (void)private_key;
  (void)public_key;
  return OTCRYPTO_NOT_IMPLEMENTED;
}

OT_WARN_UNUSED_RESULT
static status_t ed25519_private_key_length_check(
    const otcrypto_blinded_key_t *private_key) {
  if (private_key->keyblob == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Ensure the key isn't hardware backed (we don't support these yet).
  if (launder32(private_key->config.hw_backed) != kHardenedBoolFalse) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(private_key->config.hw_backed, kHardenedBoolFalse);

  // Check the (unmasked) length.
  if (launder32(private_key->config.key_length) != kEd25519SecretBytes) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(private_key->config.key_length, kEd25519SecretBytes);

  // Check the keyblob length.
  if (launder32(private_key->keyblob_length) != sizeof(ed25519_secret_t)) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(private_key->keyblob_length, sizeof(ed25519_secret_t));

  return OTCRYPTO_OK;
}

OT_WARN_UNUSED_RESULT
static status_t ed25519_signature_length_check(size_t len) {
  if (launder32(len) > UINT32_MAX / sizeof(uint32_t) ||
      launder32(len) * sizeof(uint32_t) != sizeof(ed25519_signature_t)) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(len * sizeof(uint32_t), sizeof(ed25519_signature_t));

  return OTCRYPTO_OK;
}

OT_WARN_UNUSED_RESULT
static status_t construct_hash_h(uint32_t hash_h[kEd25519HashWords],
                                 const otcrypto_blinded_key_t *private_key) {
  // Copy the private key into a byte buffer.
  uint8_t private_key_data_buf[kEd25519SecretBytes];
  otcrypto_const_byte_buf_t private_key_buf = {
      .data = private_key_data_buf,
      .len = kEd25519SecretBytes,
  };

  // TODO(lowrisc/opentitan#17711) Change to `hardened_memcpy`.
  memcpy(private_key_data_buf, private_key->keyblob, kEd25519SecretBytes);

  // Prepare a struct for the hashed private key.
  uint32_t hash_h_buf[kEd25519HashWords];
  otcrypto_hash_digest_t hash_h_digest = {
      .data = hash_h_buf,
      .len = kEd25519HashWords,
  };

  HARDENED_TRY(otcrypto_sha2_512(private_key_buf, &hash_h_digest));

  // Copy the hashed private key into the provided buffer.
  // TODO(lowrisc/opentitan#17711) Change to `hardened_memcpy`.
  memcpy(hash_h, hash_h_buf, kEd25519HashBytes);

  return OTCRYPTO_OK;
}

otcrypto_status_t otcrypto_ed25519_sign_async_start(
    const otcrypto_blinded_key_t *private_key,
    otcrypto_const_byte_buf_t input_message, otcrypto_const_byte_buf_t context,
    otcrypto_eddsa_sign_mode_t sign_mode,
    otcrypto_session_token_t *session_token) {
  if (private_key == NULL || private_key->keyblob == NULL ||
      input_message.data == NULL || session_token == NULL ||
      (context.data == NULL && context.len != 0)) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Check that the entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  // Check the sign mode and message/context constraints.
  if (launder32(sign_mode) == kOtcryptoEddsaSignModeHashEddsa) {
    HARDENED_CHECK_EQ(sign_mode, kOtcryptoEddsaSignModeHashEddsa);
    if (launder32(input_message.len) != kEd25519PreHashBytes) {
      return OTCRYPTO_BAD_ARGS;
    }
    HARDENED_CHECK_EQ(input_message.len, kEd25519PreHashBytes);
    if (launder32(context.len) > kEd25519ContextBytes) {
      return OTCRYPTO_BAD_ARGS;
    }
    HARDENED_CHECK_LE(context.len, kEd25519ContextBytes);
  } else if (launder32(sign_mode) == kOtcryptoEddsaSignModeEddsa) {
    HARDENED_CHECK_EQ(sign_mode, kOtcryptoEddsaSignModeEddsa);
    if (launder32(context.len) != 0) {
      return OTCRYPTO_BAD_ARGS;
    }
    HARDENED_CHECK_EQ(context.len, 0);
  } else {
    return OTCRYPTO_BAD_ARGS;
  }

  // Check the integrity of the private key.
  if (launder32(integrity_blinded_key_check(private_key)) !=
      kHardenedBoolTrue) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(integrity_blinded_key_check(private_key),
                    kHardenedBoolTrue);

  // Ensure that the key mode is correct.
  if (launder32(private_key->config.key_mode) != kOtcryptoKeyModeEd25519) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(private_key->config.key_mode, kOtcryptoKeyModeEd25519);

  // Check the private key length.
  HARDENED_TRY(ed25519_private_key_length_check(private_key));

  // Hash the private key.
  uint32_t hash_h[kEd25519HashWords];
  HARDENED_TRY(construct_hash_h(hash_h, private_key));

  // Start the asynchronous signature-generation routine.
  if (launder32(sign_mode) == kOtcryptoEddsaSignModeHashEddsa) {
    HARDENED_CHECK_EQ(sign_mode, kOtcryptoEddsaSignModeHashEddsa);
    // Copy the input message into a 32-bit aligned buffer.
    uint32_t input_message_aligned[kEd25519PreHashWords];
    memcpy(input_message_aligned, input_message.data, kEd25519PreHashBytes);
    // Copy the context into a 32-bit aligned buffer.
    size_t context_wordlen = ceil_div(context.len, sizeof(uint32_t));
    uint32_t context_aligned[kEd25519ContextWords];
    // TODO(lowrisc/opentitan#17711) Change to `hardened_memcpy`.
    memset(context_aligned, 0, context_wordlen * sizeof(uint32_t));
    memcpy(context_aligned, context.data, context.len);
    return ed25519_sign_hash_start(input_message_aligned, hash_h,
                                   context_aligned, context.len, session_token);
  } else if (launder32(sign_mode) == kOtcryptoEddsaSignModeEddsa) {
    HARDENED_CHECK_EQ(sign_mode, kOtcryptoEddsaSignModeEddsa);
    return ed25519_sign_pure_start(input_message.data, input_message.len,
                                   hash_h, session_token);
  }
  return OTCRYPTO_BAD_ARGS;
}

otcrypto_status_t otcrypto_ed25519_sign_async_finalize(
    otcrypto_session_token_t session_token,
    otcrypto_eddsa_sign_mode_t sign_mode, otcrypto_word32_buf_t signature) {
  if (signature.data == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Ensure the entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  // Check the signature length.
  HARDENED_TRY(ed25519_signature_length_check(signature.len));
  ed25519_signature_t *sig_ed25519 = (ed25519_signature_t *)signature.data;

  // Note: This operation wipes DMEM, so if an error occurs after this
  // point then the signature would be unrecoverable. This should be the
  // last potentially error-causing line before returning to the caller.
  if (launder32(sign_mode) == kOtcryptoEddsaSignModeHashEddsa) {
    HARDENED_CHECK_EQ(sign_mode, kOtcryptoEddsaSignModeHashEddsa);
    return ed25519_sign_hash_finalize(session_token, sig_ed25519);
  } else if (launder32(sign_mode) == kOtcryptoEddsaSignModeEddsa) {
    HARDENED_CHECK_EQ(sign_mode, kOtcryptoEddsaSignModeEddsa);
    return ed25519_sign_pure_finalize(session_token, sig_ed25519);
  }
  return OTCRYPTO_BAD_ARGS;
}

OT_WARN_UNUSED_RESULT
static status_t ed25519_public_key_length_check(
    const otcrypto_unblinded_key_t *public_key) {
  if (launder32(public_key->key_length) != sizeof(ed25519_point_t)) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(public_key->key_length, sizeof(ed25519_point_t));
  return OTCRYPTO_OK;
}

OT_WARN_UNUSED_RESULT
static status_t construct_hash_k(uint32_t hash_k[kEd25519HashWords],
                                 otcrypto_const_word32_buf_t signature,
                                 otcrypto_const_byte_buf_t context,
                                 const otcrypto_unblinded_key_t *public_key,
                                 otcrypto_const_byte_buf_t input_message,
                                 otcrypto_eddsa_sign_mode_t sign_mode) {
  // Initialize the SHA-512 computation.
  otcrypto_sha2_context_t ctx;
  HARDENED_TRY(otcrypto_sha2_init(kOtcryptoHashModeSha512, &ctx));

  if (launder32(sign_mode) == kOtcryptoEddsaSignModeHashEddsa) {
    // HashEd25519: include dom2(1, ctx) prefix (RFC 8032 5.1).
    HARDENED_CHECK_EQ(sign_mode, kOtcryptoEddsaSignModeHashEddsa);
    uint8_t domain_sep_data[34] = {'S', 'i', 'g', 'E', 'd', '2',  '5', '5', '1',
                                   '9', ' ', 'n', 'o', ' ', 'E',  'd', '2', '5',
                                   '5', '1', '9', ' ', 'c', 'o',  'l', 'l', 'i',
                                   's', 'i', 'o', 'n', 's', 0x01, 0x00};
    domain_sep_data[33] = (uint8_t)context.len;
    otcrypto_const_byte_buf_t domain_sep_buf = {
        .data = domain_sep_data,
        .len = sizeof(domain_sep_data),
    };
    HARDENED_TRY(otcrypto_sha2_update(&ctx, domain_sep_buf));
    HARDENED_TRY(otcrypto_sha2_update(&ctx, context));
  }
  // Pure Ed25519: no domain separator (RFC 8032 5.1.7).

  // Update with the first half of the signature, R.
  otcrypto_const_byte_buf_t signature_point_buf = {
      .data = (const uint8_t *)signature.data,
      .len = kEd25519PointBytes,
  };
  HARDENED_TRY(otcrypto_sha2_update(&ctx, signature_point_buf));

  // Update with the public key, A.
  otcrypto_const_byte_buf_t public_key_buf = {
      .data = (uint8_t *)public_key->key,
      .len = kEd25519PointBytes,
  };
  HARDENED_TRY(otcrypto_sha2_update(&ctx, public_key_buf));

  // Update with the message (PH(M) for HashEd25519, raw M for pure).
  HARDENED_TRY(otcrypto_sha2_update(&ctx, input_message));

  // Finalize the computed digest.
  otcrypto_hash_digest_t hash_k_digest = {
      .data = hash_k,
      .len = kEd25519HashWords,
  };
  HARDENED_TRY(otcrypto_sha2_final(&ctx, &hash_k_digest));

  return OTCRYPTO_OK;
}

otcrypto_status_t otcrypto_ed25519_verify_async_start(
    const otcrypto_unblinded_key_t *public_key,
    otcrypto_const_byte_buf_t input_message, otcrypto_const_byte_buf_t context,
    otcrypto_eddsa_sign_mode_t sign_mode, otcrypto_const_word32_buf_t signature,
    otcrypto_session_token_t *session_token) {
  if (public_key == NULL || signature.data == NULL ||
      input_message.data == NULL || public_key->key == NULL ||
      session_token == NULL || (context.data == NULL && context.len != 0)) {
    return OTCRYPTO_BAD_ARGS;
  }

  // Ensure the entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  // Check the integrity of the public key.
  if (launder32(integrity_unblinded_key_check(public_key)) !=
      kHardenedBoolTrue) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(integrity_unblinded_key_check(public_key),
                    kHardenedBoolTrue);

  // Check the public key mode.
  if (launder32(public_key->key_mode) != kOtcryptoKeyModeEd25519) {
    return OTCRYPTO_BAD_ARGS;
  }
  HARDENED_CHECK_EQ(public_key->key_mode, kOtcryptoKeyModeEd25519);

  // Check the public key size.
  HARDENED_TRY(ed25519_public_key_length_check(public_key));
  ed25519_point_t *pk = (ed25519_point_t *)public_key->key;

  // Check the sign mode.
  if (launder32(sign_mode) == kOtcryptoEddsaSignModeHashEddsa) {
    HARDENED_CHECK_EQ(sign_mode, kOtcryptoEddsaSignModeHashEddsa);
    // HashEd25519: message must be the pre-hash output (64 bytes).
    if (launder32(input_message.len) != kEd25519PreHashBytes) {
      return OTCRYPTO_BAD_ARGS;
    }
    HARDENED_CHECK_EQ(input_message.len, kEd25519PreHashBytes);
    if (launder32(context.len) > kEd25519ContextBytes) {
      return OTCRYPTO_BAD_ARGS;
    }
    HARDENED_CHECK_LE(context.len, kEd25519ContextBytes);
  } else if (launder32(sign_mode) == kOtcryptoEddsaSignModeEddsa) {
    HARDENED_CHECK_EQ(sign_mode, kOtcryptoEddsaSignModeEddsa);
    // Pure Ed25519: context must be empty.
    if (launder32(context.len) != 0) {
      return OTCRYPTO_BAD_ARGS;
    }
    HARDENED_CHECK_EQ(context.len, 0);
  } else {
    return OTCRYPTO_BAD_ARGS;
  }

  // Check the signature lengths.
  HARDENED_TRY(ed25519_signature_length_check(signature.len));
  const ed25519_signature_t *sig = (const ed25519_signature_t *)signature.data;

  // Compute the hash k = SHA-512([dom2] || R || A || M).
  uint32_t hash_k[kEd25519HashWords];
  HARDENED_TRY(construct_hash_k(hash_k, signature, context, public_key,
                                input_message, sign_mode));

  // Start the asynchronous signature-verification routine.
  return ed25519_verify_start(sig, hash_k, pk, session_token);
}

otcrypto_status_t otcrypto_ed25519_verify_async_finalize(
    otcrypto_const_word32_buf_t signature,
    otcrypto_session_token_t session_token,
    hardened_bool_t *verification_result) {
  if (verification_result == NULL) {
    return OTCRYPTO_BAD_ARGS;
  }
  *verification_result = kHardenedBoolFalse;

  // Ensure the entropy complex is initialized.
  HARDENED_TRY(entropy_complex_check());

  HARDENED_TRY(ed25519_signature_length_check(signature.len));
  return ed25519_verify_finalize(session_token, verification_result);
}
