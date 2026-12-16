// Copyright lowRISC contributors (OpenTitan project).
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

#ifndef OPENTITAN_SW_DEVICE_TESTS_CRYPTO_CRYPTOTEST_JSON_ECDH_COMMANDS_H_
#define OPENTITAN_SW_DEVICE_TESTS_CRYPTO_CRYPTOTEST_JSON_ECDH_COMMANDS_H_
#include "sw/device/lib/ujson/ujson_derive.h"
#ifdef __cplusplus
extern "C" {
#endif

#define MODULE_ID MAKE_MODULE_ID('j', 'e', 'h')

#define ECDH_CMD_MAX_PRIVATE_KEY_BYTES 48
#define ECDH_CMD_MAX_SHARED_SECRET_BYTES 48
#define ECDH_CMD_MAX_COORDINATE_BYTES 48
#define ECDH_CMD_MAX_PRIVATE_KEY_SHARE_BYTES 64

// clang-format off

#define ECDH_OPERATION(_, value) \
    value(_, KeygenDerive) \
    value(_, Derive)
UJSON_SERDE_ENUM(CryptotestEcdhOperation, cryptotest_ecdh_operation_t, ECDH_OPERATION);

#define ECDH_CURVE(_, value) \
    value(_, P256) \
    value(_, P384)
UJSON_SERDE_ENUM(CryptotestEcdhCurve, cryptotest_ecdh_curve_t, ECDH_CURVE);

#define ECDH_PRIVATE_KEY(field, string, bytes) \
    bytes(d0, ECDH_CMD_MAX_PRIVATE_KEY_SHARE_BYTES, d0_len) \
    field(d0_len, size_t) \
    bytes(d1, ECDH_CMD_MAX_PRIVATE_KEY_SHARE_BYTES, d1_len) \
    field(d1_len, size_t)
UJSON_SERDE_STRUCT(CryptotestEcdhPrivateKey, cryptotest_ecdh_private_key_t, ECDH_PRIVATE_KEY);

#define ECDH_COORDINATE(field, string, bytes) \
    bytes(coordinate, ECDH_CMD_MAX_COORDINATE_BYTES, coordinate_len) \
    field(coordinate_len, size_t)
UJSON_SERDE_STRUCT(CryptotestEcdhCoordinate, cryptotest_ecdh_coordinate_t, ECDH_COORDINATE);

#define ECDH_KEYGEN_DERIVE_OUTPUT(field, string, bytes) \
    field(ok, uint8_t) \
    bytes(d0, ECDH_CMD_MAX_PRIVATE_KEY_SHARE_BYTES, d0_len) \
    field(d0_len, size_t) \
    bytes(d1, ECDH_CMD_MAX_PRIVATE_KEY_SHARE_BYTES, d1_len) \
    field(d1_len, size_t) \
    bytes(px, ECDH_CMD_MAX_COORDINATE_BYTES, px_len) \
    field(px_len, size_t) \
    bytes(py, ECDH_CMD_MAX_COORDINATE_BYTES, py_len) \
    field(py_len, size_t) \
    bytes(shared_secret, ECDH_CMD_MAX_SHARED_SECRET_BYTES, shared_secret_len) \
    field(shared_secret_len, size_t)
UJSON_SERDE_STRUCT(CryptotestEcdhKeygenDeriveOutput, cryptotest_ecdh_keygen_derive_output_t, ECDH_KEYGEN_DERIVE_OUTPUT);

#define ECDH_DERIVE_OUTPUT(field, string, bytes) \
    field(ok, uint8_t) \
    bytes(shared_secret, ECDH_CMD_MAX_SHARED_SECRET_BYTES, shared_secret_len) \
    field(shared_secret_len, size_t)
UJSON_SERDE_STRUCT(CryptotestEcdhDeriveOutput, cryptotest_ecdh_derive_output_t, ECDH_DERIVE_OUTPUT);

#undef MODULE_ID

// clang-format on

#ifdef __cplusplus
}
#endif
#endif  // OPENTITAN_SW_DEVICE_TESTS_CRYPTO_CRYPTOTEST_JSON_ECDH_COMMANDS_H_
