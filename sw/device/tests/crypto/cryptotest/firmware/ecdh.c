// Copyright lowRISC contributors (OpenTitan project).
// Copyright zeroRISC Inc.
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

#include "sw/device/tests/crypto/cryptotest/firmware/ecdh.h"

#include "sw/device/lib/base/memory.h"
#include "sw/device/lib/base/status.h"
#include "sw/device/lib/crypto/impl/ecc/p256.h"
#include "sw/device/lib/crypto/impl/ecc/p384.h"
#include "sw/device/lib/crypto/impl/integrity.h"
#include "sw/device/lib/crypto/impl/keyblob.h"
#include "sw/device/lib/crypto/include/datatypes.h"
#include "sw/device/lib/crypto/include/ecc_p256.h"
#include "sw/device/lib/crypto/include/ecc_p384.h"
#include "sw/device/lib/crypto/include/key_transport.h"
#include "sw/device/lib/runtime/log.h"
#include "sw/device/lib/testing/test_framework/ujson_ottf.h"
#include "sw/device/lib/ujson/ujson.h"
#include "sw/device/tests/crypto/cryptotest/json/ecdh_commands.h"

enum {
  /**
   * Bytes in one share of an unmasked P-256 private key.
   */
  kP256PrivateKeyBytes = 32,
  /**
   * Bytes in one share of a masked P-256 private key.
   */
  kP256MaskedPrivateKeyBytes = 40,
  /**
   * Words in one share of a masked P-256 private key.
   */
  kP256MaskedPrivateKeyWords = kP256MaskedPrivateKeyBytes / sizeof(uint32_t),
  /**
   * Bytes in a P-256 public key coordinate.
   */
  kP256CoordinateBytes = 32,
  /**
   * Words in a P-256 public key coordinate.
   */
  kP256CoordinateWords = kP256CoordinateBytes / sizeof(uint32_t),
  /**
   * Bytes in one share of an unmasked P-384 private key.
   */
  kP384PrivateKeyBytes = 48,
  /**
   * Bytes in one share of a masked P-384 private key.
   */
  kP384MaskedPrivateKeyBytes = 56,
  /**
   * Words in one share of a masked P-384 private key.
   */
  kP384MaskedPrivateKeyWords = kP384MaskedPrivateKeyBytes / sizeof(uint32_t),
  /**
   * Bytes in a P-384 public key coordinate.
   */
  kP384CoordinateBytes = 48,
  /**
   * Words in a P-384 public key coordinate.
   */
  kP384CoordinateWords = kP384CoordinateBytes / sizeof(uint32_t),
};

/**
 * Constructs a private key, public key, peer public key, and shared secret for
 * performing a P-256 ECDH key exchange.
 *
 * @param uj_private_key Private key value to assign (ignored if NULL).
 * @param uj_px Public key x-coordinate to assign (ignored if NULL).
 * @param uj_py Public key y-coordinate to assign (ignored if NULL).
 * @param uj_qx Peer public key x-coordinate to assign (ignored if NULL).
 * @param uj_qy Peer public key y-coordinate to assign (ignored if NULL).
 * @param[out] private_key Private key (not assigned if NULL).
 * @param[out] public_key Public key (not assigned if NULL).
 * @param[out] peer_public_key Peer public key (not assigned if NULL).
 * @param[out] shared_secret Shared secret (not assigned if NULL).
 * @param[out] s ECDH test scratch struct used to back constructed keys.
 */
static void set_p256_params(
    cryptotest_ecdh_private_key_t *uj_private_key,
    cryptotest_ecdh_coordinate_t *uj_px, cryptotest_ecdh_coordinate_t *uj_py,
    cryptotest_ecdh_coordinate_t *uj_qx, cryptotest_ecdh_coordinate_t *uj_qy,
    otcrypto_blinded_key_t *private_key, otcrypto_unblinded_key_t *public_key,
    otcrypto_unblinded_key_t *peer_public_key,
    otcrypto_blinded_key_t *shared_secret, ecdh_test_scratch_t *s) {
  if (uj_private_key != NULL) {
    memset(&s->sk.p256.share0, 0, kP256MaskedPrivateKeyBytes);
    memcpy(&s->sk.p256.share0, uj_private_key->d0, uj_private_key->d0_len);
    memset(&s->sk.p256.share1, 0, kP256MaskedPrivateKeyBytes);
    memcpy(&s->sk.p256.share1, uj_private_key->d1, uj_private_key->d1_len);
  }
  if (private_key != NULL) {
    private_key->config = (otcrypto_key_config_t){
        .version = kOtcryptoLibVersion1,
        .key_mode = kOtcryptoKeyModeEcdhP256,
        .key_length = kP256PrivateKeyBytes,
        .hw_backed = kHardenedBoolFalse,
        .exportable = kHardenedBoolTrue,
        .security_level = kOtcryptoKeySecurityLevelPassiveRemote,
    };
    private_key->keyblob = (uint32_t *)&s->sk.p256;
    private_key->checksum = integrity_blinded_checksum(private_key);
  }

  if (uj_px != NULL && uj_py != NULL) {
    memset(&s->pk.p256.x, 0, kP256CoordinateBytes);
    memcpy(&s->pk.p256.x, uj_px->coordinate, uj_px->coordinate_len);
    memset(&s->pk.p256.y, 0, kP256CoordinateBytes);
    memcpy(&s->pk.p256.y, uj_py->coordinate, uj_py->coordinate_len);
  }
  if (public_key != NULL) {
    public_key->key_mode = kOtcryptoKeyModeEcdhP256;
    public_key->key_length = kP256CoordinateBytes * 2;
    public_key->key = (uint32_t *)&s->pk.p256;
    public_key->checksum = integrity_unblinded_checksum(public_key);
  }

  if (uj_qx != NULL && uj_qy != NULL) {
    memset(&s->peer_pk.p256.x, 0, kP256CoordinateBytes);
    memcpy(&s->peer_pk.p256.x, uj_qx->coordinate, uj_qx->coordinate_len);
    memset(&s->peer_pk.p256.y, 0, kP256CoordinateBytes);
    memcpy(&s->peer_pk.p256.y, uj_qy->coordinate, uj_qy->coordinate_len);
  }
  if (peer_public_key != NULL) {
    peer_public_key->key_mode = kOtcryptoKeyModeEcdhP256;
    peer_public_key->key_length = kP256CoordinateBytes * 2;
    peer_public_key->key = (uint32_t *)&s->peer_pk.p256;
    peer_public_key->checksum = integrity_unblinded_checksum(peer_public_key);
  }

  if (shared_secret != NULL) {
    memset(&s->ss, 0, kP256SharedSecretBytes * 2);
    shared_secret->config = (otcrypto_key_config_t){
        .version = kOtcryptoLibVersion1,
        .key_mode = kOtcryptoKeyModeAesCtr,
        .key_length = kP256SharedSecretBytes,
        .hw_backed = kHardenedBoolFalse,
        .exportable = kHardenedBoolTrue,
        .security_level = kOtcryptoKeySecurityLevelPassiveRemote,
    };
    shared_secret->keyblob = s->ss;
  }
}

/**
 * Constructs a private key, public key, peer public key, and shared secret for
 * performing a P-384 ECDH key exchange.
 *
 * @param uj_private_key Private key value to assign (ignored if NULL).
 * @param uj_px Public key x-coordinate to assign (ignored if NULL).
 * @param uj_py Public key y-coordinate to assign (ignored if NULL).
 * @param uj_qx Peer public key x-coordinate to assign (ignored if NULL).
 * @param uj_qy Peer public key y-coordinate to assign (ignored if NULL).
 * @param[out] private_key Private key (not assigned if NULL).
 * @param[out] public_key Public key (not assigned if NULL).
 * @param[out] peer_public_key Peer public key (not assigned if NULL).
 * @param[out] shared_secret Shared secret (not assigned if NULL).
 * @param[out] s ECDH test scratch struct used to back constructed keys.
 */
static void set_p384_params(
    cryptotest_ecdh_private_key_t *uj_private_key,
    cryptotest_ecdh_coordinate_t *uj_px, cryptotest_ecdh_coordinate_t *uj_py,
    cryptotest_ecdh_coordinate_t *uj_qx, cryptotest_ecdh_coordinate_t *uj_qy,
    otcrypto_blinded_key_t *private_key, otcrypto_unblinded_key_t *public_key,
    otcrypto_unblinded_key_t *peer_public_key,
    otcrypto_blinded_key_t *shared_secret, ecdh_test_scratch_t *s) {
  if (uj_private_key != NULL) {
    memset(&s->sk.p384.share0, 0, kP384MaskedPrivateKeyBytes);
    memcpy(&s->sk.p384.share0, uj_private_key->d0, uj_private_key->d0_len);
    memset(&s->sk.p384.share1, 0, kP384MaskedPrivateKeyBytes);
    memcpy(&s->sk.p384.share1, uj_private_key->d1, uj_private_key->d1_len);
  }
  if (private_key != NULL) {
    private_key->config = (otcrypto_key_config_t){
        .version = kOtcryptoLibVersion1,
        .key_mode = kOtcryptoKeyModeEcdhP384,
        .key_length = kP384PrivateKeyBytes,
        .hw_backed = kHardenedBoolFalse,
        .exportable = kHardenedBoolTrue,
        .security_level = kOtcryptoKeySecurityLevelPassiveRemote,
    };
    private_key->keyblob = (uint32_t *)&s->sk.p384;
    private_key->checksum = integrity_blinded_checksum(private_key);
  }

  if (uj_px != NULL && uj_py != NULL) {
    memset(&s->pk.p384.x, 0, kP384CoordinateBytes);
    memcpy(&s->pk.p384.x, uj_px->coordinate, uj_px->coordinate_len);
    memset(&s->pk.p384.y, 0, kP384CoordinateBytes);
    memcpy(&s->pk.p384.y, uj_py->coordinate, uj_py->coordinate_len);
  }
  if (public_key != NULL) {
    public_key->key_mode = kOtcryptoKeyModeEcdhP384;
    public_key->key_length = kP384CoordinateBytes * 2;
    public_key->key = (uint32_t *)&s->pk.p384;
    public_key->checksum = integrity_unblinded_checksum(public_key);
  }

  if (uj_qx != NULL && uj_qy != NULL) {
    memset(&s->peer_pk.p384.x, 0, kP384CoordinateBytes);
    memcpy(&s->peer_pk.p384.x, uj_qx->coordinate, uj_qx->coordinate_len);
    memset(&s->peer_pk.p384.y, 0, kP384CoordinateBytes);
    memcpy(&s->peer_pk.p384.y, uj_qy->coordinate, uj_qy->coordinate_len);
  }
  if (peer_public_key != NULL) {
    peer_public_key->key_mode = kOtcryptoKeyModeEcdhP384;
    peer_public_key->key_length = kP384CoordinateBytes * 2;
    peer_public_key->key = (uint32_t *)&s->peer_pk.p384;
    peer_public_key->checksum = integrity_unblinded_checksum(peer_public_key);
  }

  if (shared_secret != NULL) {
    memset(&s->ss, 0, kP384SharedSecretBytes * 2);
    shared_secret->config = (otcrypto_key_config_t){
        .version = kOtcryptoLibVersion1,
        .key_mode = kOtcryptoKeyModeAesCtr,
        .key_length = kP384SharedSecretBytes,
        .hw_backed = kHardenedBoolFalse,
        .exportable = kHardenedBoolTrue,
        .security_level = kOtcryptoKeySecurityLevelPassiveRemote,
    };
    shared_secret->keyblob = s->ss;
  }
}

static status_t handle_ecdh_derive(ujson_t *uj, ecdh_test_scratch_t *s) {
  // Declare ECDH parameter ujson deserializer types
  cryptotest_ecdh_curve_t uj_curve;
  cryptotest_ecdh_private_key_t uj_private_key;
  cryptotest_ecdh_coordinate_t uj_qx;
  cryptotest_ecdh_coordinate_t uj_qy;

  // Deserialize ujson byte stream into ECDH parameters
  TRY(ujson_deserialize_cryptotest_ecdh_curve_t(uj, &uj_curve));
  TRY(ujson_deserialize_cryptotest_ecdh_private_key_t(uj, &uj_private_key));
  TRY(ujson_deserialize_cryptotest_ecdh_coordinate_t(uj, &uj_qx));
  TRY(ujson_deserialize_cryptotest_ecdh_coordinate_t(uj, &uj_qy));

  size_t sk_share_len;
  size_t ss_share_len;
  switch (uj_curve) {
    case kCryptotestEcdhCurveP256:
      sk_share_len = kP256MaskedPrivateKeyBytes;
      ss_share_len = kP256SharedSecretBytes;
      break;
    case kCryptotestEcdhCurveP384:
      sk_share_len = kP384MaskedPrivateKeyBytes;
      ss_share_len = kP384SharedSecretBytes;
      break;
    default:
      LOG_ERROR("Unsupported ECC curve: %d", uj_curve);
      return INVALID_ARGUMENT();
  }
  otcrypto_unblinded_key_t peer_public_key;
  otcrypto_blinded_key_t private_key = {.keyblob_length = sk_share_len * 2};
  otcrypto_blinded_key_t shared_secret = {.keyblob_length = ss_share_len * 2};

  otcrypto_status_t status;
  switch (uj_curve) {
    case kCryptotestEcdhCurveP256: {
      if (uj_private_key.d0_len > kP256MaskedPrivateKeyBytes ||
          uj_private_key.d1_len > kP256MaskedPrivateKeyBytes) {
        LOG_ERROR(
            "Bad P-256 private key share length (should both be <= %d): (d0 = "
            "%d, "
            "d1 "
            "= %d)",
            kP256PrivateKeyBytes, uj_private_key.d0_len, uj_private_key.d1_len);
        return INVALID_ARGUMENT();
      }
      if (uj_qx.coordinate_len > kP256CoordinateBytes ||
          uj_qy.coordinate_len > kP256CoordinateBytes) {
        LOG_ERROR(
            "Bad P-256 coordinate length (should both be <= %d): (x = %d, y = "
            "%d)",
            kP256CoordinateBytes, uj_qx.coordinate_len, uj_qy.coordinate_len);
        return INVALID_ARGUMENT();
      }

      set_p256_params(&uj_private_key, /*uj_px=*/NULL, /*uj_py=*/NULL, &uj_qx,
                      &uj_qy, &private_key, /*public_key=*/NULL,
                      &peer_public_key, &shared_secret, s);
      status =
          otcrypto_ecdh_p256(&private_key, &peer_public_key, &shared_secret);
      break;
    }
    case kCryptotestEcdhCurveP384:
      if (uj_private_key.d0_len > kP384MaskedPrivateKeyBytes ||
          uj_private_key.d1_len > kP384MaskedPrivateKeyBytes) {
        LOG_ERROR(
            "Bad P-384 private key share length (should both be <= %d): (d0 = "
            "%d, "
            "d1 "
            "= %d)",
            kP384PrivateKeyBytes, uj_private_key.d0_len, uj_private_key.d1_len);
        return INVALID_ARGUMENT();
      }
      if (uj_qx.coordinate_len > kP384CoordinateBytes ||
          uj_qy.coordinate_len > kP384CoordinateBytes) {
        LOG_ERROR(
            "Bad P-384 coordinate length (should both be <= %d): (x = %d, y = "
            "%d)",
            kP384CoordinateBytes, uj_qx.coordinate_len, uj_qy.coordinate_len);
        return INVALID_ARGUMENT();
      }

      set_p384_params(&uj_private_key, /*uj_px=*/NULL, /*uj_py=*/NULL, &uj_qx,
                      &uj_qy, &private_key, /*public_key=*/NULL,
                      &peer_public_key, &shared_secret, s);
      status =
          otcrypto_ecdh_p384(&private_key, &peer_public_key, &shared_secret);
      break;
    default:
      // Unreachable
      return INTERNAL();
  }

  bool valid = false;
  switch (status.value) {
    case kOtcryptoStatusValueOk:
      valid = true;
      break;
    case kOtcryptoStatusValueBadArgs:
      memset(s->ss, 0, ss_share_len * 2);
      shared_secret.checksum = integrity_blinded_checksum(&shared_secret);
      break;
    default:
      TRY(status);
      break;
  }

  // Unmask the shared secret.
  size_t ss_share_words = ss_share_len / sizeof(uint32_t);
  uint32_t ss_share0[kP384SharedSecretWords];
  uint32_t ss_share1[kP384SharedSecretWords];
  TRY(otcrypto_export_blinded_key(
      &shared_secret,
      (otcrypto_word32_buf_t){.data = ss_share0, .len = ss_share_words},
      (otcrypto_word32_buf_t){.data = ss_share1, .len = ss_share_words}));
  for (size_t i = 0; i < ss_share_words; i++) {
    ss_share0[i] ^= ss_share1[i];
  }

  cryptotest_ecdh_derive_output_t *uj_output = &s->work.derive_out;
  memcpy(uj_output->shared_secret, ss_share0, ss_share_len);
  uj_output->shared_secret_len = ss_share_len;
  uj_output->ok = (uint8_t)valid;
  RESP_OK(ujson_serialize_cryptotest_ecdh_derive_output_t, uj, uj_output);
  return OK_STATUS();
}

static status_t handle_ecdh_keygen_derive(ujson_t *uj, ecdh_test_scratch_t *s) {
  // Declare ECDH parameter ujson deserializer types
  cryptotest_ecdh_curve_t uj_curve;
  cryptotest_ecdh_coordinate_t uj_qx;
  cryptotest_ecdh_coordinate_t uj_qy;

  // Deserialize ujson byte stream into ECDH parameters
  TRY(ujson_deserialize_cryptotest_ecdh_curve_t(uj, &uj_curve));
  TRY(ujson_deserialize_cryptotest_ecdh_coordinate_t(uj, &uj_qx));
  TRY(ujson_deserialize_cryptotest_ecdh_coordinate_t(uj, &uj_qy));

  size_t sk_share_len;
  size_t ss_share_len;
  switch (uj_curve) {
    case kCryptotestEcdhCurveP256:
      sk_share_len = kP256MaskedPrivateKeyBytes;
      ss_share_len = kP256SharedSecretBytes;
      break;
    case kCryptotestEcdhCurveP384:
      sk_share_len = kP384MaskedPrivateKeyBytes;
      ss_share_len = kP384SharedSecretBytes;
      break;
    default:
      LOG_ERROR("Unsupported ECC curve: %d", uj_curve);
      return INVALID_ARGUMENT();
  }
  otcrypto_unblinded_key_t public_key;
  otcrypto_unblinded_key_t peer_public_key;
  otcrypto_blinded_key_t private_key = {.keyblob_length = sk_share_len * 2};
  otcrypto_blinded_key_t shared_secret = {.keyblob_length = ss_share_len * 2};

  otcrypto_status_t status;
  switch (uj_curve) {
    case kCryptotestEcdhCurveP256:
      if (uj_qx.coordinate_len > kP256CoordinateBytes ||
          uj_qy.coordinate_len > kP256CoordinateBytes) {
        LOG_ERROR(
            "Bad P-256 coordinate length (should both be <= %d): (x = %d, y = "
            "%d)",
            kP256CoordinateBytes, uj_qx.coordinate_len, uj_qy.coordinate_len);
        return INVALID_ARGUMENT();
      }

      set_p256_params(/*uj_private_key=*/NULL, /*uj_px=*/NULL, /*uj_py=*/NULL,
                      &uj_qx, &uj_qy, &private_key, &public_key,
                      &peer_public_key, &shared_secret, s);
      TRY(otcrypto_ecdh_p256_keygen(&private_key, &public_key));
      status =
          otcrypto_ecdh_p256(&private_key, &peer_public_key, &shared_secret);
      break;
    case kCryptotestEcdhCurveP384:
      if (uj_qx.coordinate_len > kP384CoordinateBytes ||
          uj_qy.coordinate_len > kP384CoordinateBytes) {
        LOG_ERROR(
            "Bad P-384 coordinate length (should both be <= %d): (x = %d, y = "
            "%d)",
            kP384CoordinateBytes, uj_qx.coordinate_len, uj_qy.coordinate_len);
        return INVALID_ARGUMENT();
      }

      set_p384_params(/*uj_private_key=*/NULL, /*uj_px=*/NULL, /*uj_py=*/NULL,
                      &uj_qx, &uj_qy, &private_key, &public_key,
                      &peer_public_key, &shared_secret, s);
      TRY(otcrypto_ecdh_p384_keygen(&private_key, &public_key));
      status =
          otcrypto_ecdh_p384(&private_key, &peer_public_key, &shared_secret);
      break;
    default:
      // Unreachable
      return INTERNAL();
  }

  bool valid = false;
  switch (status.value) {
    case kOtcryptoStatusValueOk:
      valid = true;
      break;
    case kOtcryptoStatusValueBadArgs:
      memset(s->ss, 0, ss_share_len * 2);
      shared_secret.checksum = integrity_blinded_checksum(&shared_secret);
      break;
    default:
      TRY(status);
      break;
  }

  // Deconstruct the public and private keys.
  uint32_t sk_share0[kP384MaskedScalarShareWords];
  uint32_t sk_share1[kP384MaskedScalarShareWords];
  uint32_t pk_x[kP384CoordWords];
  uint32_t pk_y[kP384CoordWords];
  size_t pk_coord_len;
  switch (uj_curve) {
    case kCryptotestEcdhCurveP256:
      pk_coord_len = kP256CoordinateBytes;
      TRY(otcrypto_p256_public_key_deconstruct(
          &public_key,
          (otcrypto_word32_buf_t){
              .data = pk_x,
              .len = pk_coord_len / sizeof(uint32_t),
          },
          (otcrypto_word32_buf_t){
              .data = pk_y,
              .len = pk_coord_len / sizeof(uint32_t),
          }));
      TRY(otcrypto_p256_private_key_deconstruct(
          &private_key,
          (otcrypto_word32_buf_t){
              .data = sk_share0,
              .len = sk_share_len / sizeof(uint32_t),
          },
          (otcrypto_word32_buf_t){
              .data = sk_share1,
              .len = sk_share_len / sizeof(uint32_t),
          }));
      break;
    case kCryptotestEcdhCurveP384:
      pk_coord_len = kP384CoordinateBytes;
      TRY(otcrypto_p384_public_key_deconstruct(
          &public_key,
          (otcrypto_word32_buf_t){
              .data = pk_x,
              .len = pk_coord_len / sizeof(uint32_t),
          },
          (otcrypto_word32_buf_t){
              .data = pk_y,
              .len = pk_coord_len / sizeof(uint32_t),
          }));
      TRY(otcrypto_p384_private_key_deconstruct(
          &private_key,
          (otcrypto_word32_buf_t){
              .data = sk_share0,
              .len = sk_share_len / sizeof(uint32_t),
          },
          (otcrypto_word32_buf_t){
              .data = sk_share1,
              .len = sk_share_len / sizeof(uint32_t),
          }));
      break;
    default:
      // Unreachable
      return INTERNAL();
  }

  // Unmask the shared secret.
  size_t ss_share_words = ss_share_len / sizeof(uint32_t);
  uint32_t ss_share0[kP384SharedSecretWords];
  uint32_t ss_share1[kP384SharedSecretWords];
  TRY(otcrypto_export_blinded_key(
      &shared_secret,
      (otcrypto_word32_buf_t){.data = ss_share0, .len = ss_share_words},
      (otcrypto_word32_buf_t){.data = ss_share1, .len = ss_share_words}));
  for (size_t i = 0; i < ss_share_words; i++) {
    ss_share0[i] ^= ss_share1[i];
  }

  cryptotest_ecdh_keygen_derive_output_t *uj_output =
      &s->work.keygen_derive_out;
  memcpy(uj_output->d0, sk_share0, sk_share_len);
  uj_output->d0_len = sk_share_len;
  memcpy(uj_output->d1, sk_share1, sk_share_len);
  uj_output->d1_len = sk_share_len;
  memcpy(uj_output->px, pk_x, pk_coord_len);
  uj_output->px_len = ss_share_len;
  memcpy(uj_output->py, pk_y, pk_coord_len);
  uj_output->py_len = ss_share_len;
  memcpy(uj_output->shared_secret, ss_share0, ss_share_len);
  uj_output->shared_secret_len = ss_share_len;
  uj_output->ok = (uint8_t)valid;
  RESP_OK(ujson_serialize_cryptotest_ecdh_keygen_derive_output_t, uj,
          uj_output);
  return OK_STATUS();
}

status_t handle_ecdh(ujson_t *uj, ecdh_test_scratch_t *s) {
  cryptotest_ecdh_operation_t uj_op;
  TRY(ujson_deserialize_cryptotest_ecdh_operation_t(uj, &uj_op));

  switch (uj_op) {
    case kCryptotestEcdhOperationDerive:
      return handle_ecdh_derive(uj, s);
    case kCryptotestEcdhOperationKeygenDerive:
      return handle_ecdh_keygen_derive(uj, s);
    default:
      LOG_ERROR("Unsupported ECC operation: %d", uj_op);
      return INVALID_ARGUMENT();
  }
}
