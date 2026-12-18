# Copyright lowRISC contributors (OpenTitan project).
# Copyright zeroRISC Inc.
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0

package(
    default_visibility = ["//visibility:public"],
    features = ["cryptolib_warnings"],
)

load("//rules/pavona:defs.bzl", "PAVONA_CPU")
load("//hw/top:defs.bzl", "pavona_if_ip")
load("@bazel_skylib//rules:common_settings.bzl", "bool_flag")

config_setting(
    name = "crypto_status_debug",
    define_values = {
        "crypto_status_debug": "true",
    },
)

bool_flag(
    name = "skip_insn_counts",
    build_setting_default = False,
)

cc_library(
    name = "aes",
    srcs = ["aes.c"],
    hdrs = ["//sw/device/lib/crypto/include:aes.h"],
    deps = [
        ":integrity",
        ":keyblob",
        "//sw/device/lib/base:hardened_memory",
        "//sw/device/lib/base:memory",
        "//sw/device/lib/crypto/drivers:aes",
        "//sw/device/lib/crypto/drivers:entropy",
        "//sw/device/lib/crypto/drivers:rv_core_ibex",
        "//sw/device/lib/crypto/include:datatypes",
    ],
)

cc_library(
    name = "aes_gcm",
    srcs = ["aes_gcm.c"],
    hdrs = ["//sw/device/lib/crypto/include:aes_gcm.h"],
    target_compatible_with = [PAVONA_CPU],
    deps = [
        ":integrity",
        ":keyblob",
        "//sw/device/lib/base:crc32",
        "//sw/device/lib/base:hardened_memory",
        "//sw/device/lib/base:memory",
        "//sw/device/lib/crypto/drivers:aes",
        "//sw/device/lib/crypto/drivers:entropy",
        "//sw/device/lib/crypto/drivers:rv_core_ibex",
        "//sw/device/lib/crypto/impl/aes_gcm",
        "//sw/device/lib/crypto/include:datatypes",
    ],
)

cc_library(
    name = "drbg",
    srcs = ["drbg.c"],
    hdrs = ["//sw/device/lib/crypto/include:drbg.h"],
    deps = [
        ":status",
        "//sw/device/lib/base:hardened_memory",
        "//sw/device/lib/base:math",
        "//sw/device/lib/crypto/drivers:entropy",
        "//sw/device/lib/crypto/drivers:rv_core_ibex",
        "//sw/device/lib/crypto/include:datatypes",
    ],
)

cc_library(
    name = "ecc_p256",
    srcs = ["ecc_p256.c"],
    hdrs = ["//sw/device/lib/crypto/include:ecc_p256.h"],
    target_compatible_with = [PAVONA_CPU],
    deps = [
        ":integrity",
        ":keyblob",
        "//sw/device/lib/base:hardened",
        "//sw/device/lib/base:hardened_memory",
        "//sw/device/lib/crypto/drivers:entropy",
        "//sw/device/lib/crypto/drivers:hmac",
        "//sw/device/lib/crypto/impl/ecc:p256",
        "//sw/device/lib/crypto/include:datatypes",
    ],
)

cc_library(
    name = "ecc_p384",
    srcs = ["ecc_p384.c"],
    hdrs = ["//sw/device/lib/crypto/include:ecc_p384.h"],
    target_compatible_with = [PAVONA_CPU],
    deps = [
        ":integrity",
        ":keyblob",
        "//sw/device/lib/base:hardened",
        "//sw/device/lib/base:hardened_memory",
        "//sw/device/lib/crypto/drivers:entropy",
        "//sw/device/lib/crypto/drivers:hmac",
        "//sw/device/lib/crypto/impl/ecc:p384",
        "//sw/device/lib/crypto/include:datatypes",
    ],
)

cc_library(
    name = "ed25519",
    srcs = ["ed25519.c"],
    hdrs = ["//sw/device/lib/crypto/include:ed25519.h"],
    target_compatible_with = [PAVONA_CPU],
    deps = [
        ":integrity",
        ":sha2",
        ":status",
        "//sw/device/lib/base:math",
        "//sw/device/lib/crypto/drivers:entropy",
        "//sw/device/lib/crypto/impl/ecc:ed25519",
        "//sw/device/lib/crypto/include:datatypes",
    ],
)

cc_library(
    name = "hkdf",
    srcs = ["hkdf.c"],
    hdrs = ["//sw/device/lib/crypto/include:hkdf.h"],
    deps = [
        ":hmac",
        ":integrity",
        ":keyblob",
        ":status",
        "//sw/device/lib/base:hardened_memory",
        "//sw/device/lib/base:math",
        "//sw/device/lib/crypto/drivers:entropy",
        "//sw/device/lib/crypto/drivers:hmac",
        "//sw/device/lib/crypto/include:datatypes",
    ],
)

cc_library(
    name = "integrity",
    srcs = ["integrity.c"],
    hdrs = ["integrity.h"],
    deps = [
        "//sw/device/lib/base:crc32_device_library",  # force non-mock version in unit tests
        "//sw/device/lib/base:hardened",
        "//sw/device/lib/crypto/include:datatypes",
    ],
)

cc_library(
    name = "kdf_ctr",
    srcs = ["kdf_ctr.c"],
    hdrs = ["//sw/device/lib/crypto/include:kdf_ctr.h"],
    deps = [
        ":hmac",
        ":integrity",
        ":keyblob",
        ":status",
        "//sw/device/lib/base:hardened_memory",
        "//sw/device/lib/base:macros",
        "//sw/device/lib/base:math",
        "//sw/device/lib/crypto/drivers:entropy",
        "//sw/device/lib/crypto/drivers:hmac",
        "//sw/device/lib/crypto/include:datatypes",
    ],
)

cc_library(
    name = "keyblob",
    srcs = ["keyblob.c"],
    hdrs = ["keyblob.h"],
    defines = pavona_if_ip(
        "keymgr_dpe",
        ["HAS_KEYMGR_DPE"],
        ["HAS_KEYMGR"],
    ),
    deps = [
        ":integrity",
        ":status",
        "//sw/device/lib/base:hardened_memory",
        "//sw/device/lib/base:math",
        "//sw/device/lib/crypto/drivers:entropy",
        "//sw/device/lib/crypto/drivers:kmac",
        "//sw/device/lib/crypto/drivers:rv_core_ibex",
        "//sw/device/lib/crypto/include:datatypes",
    ] + pavona_if_ip(
        "keymgr_dpe",
        ["//sw/device/lib/crypto/drivers:keymgr_dpe"],
        ["//sw/device/lib/crypto/drivers:keymgr"],
    ),
)

cc_test(
    name = "keyblob_unittest",
    srcs = ["keyblob_unittest.cc"],
    deps = [
        ":keyblob",
        "@googletest//:gtest_main",
    ],
)

cc_library(
    name = "key_transport",
    srcs = ["key_transport.c"],
    hdrs = ["//sw/device/lib/crypto/include:key_transport.h"],
    deps = [
        ":status",
        "//sw/device/lib/crypto/drivers:aes",
        "//sw/device/lib/crypto/drivers:rv_core_ibex",
        "//sw/device/lib/crypto/impl:drbg",
        "//sw/device/lib/crypto/impl:integrity",
        "//sw/device/lib/crypto/impl:keyblob",
        "//sw/device/lib/crypto/impl/aes_kwp",
        "//sw/device/lib/crypto/include:datatypes",
    ],
)

cc_test(
    name = "key_transport_unittest",
    srcs = ["key_transport_unittest.cc"],
    deps = [
        ":integrity",
        ":key_transport",
        "//hw/top:aes_c_regs",
        "//hw/top/dt:aes",
        "//sw/device/lib/base:abs_mmio",
        "@googletest//:gtest_main",
    ],
)

cc_library(
    name = "kmac_kdf",
    srcs = ["kmac_kdf.c"],
    hdrs = ["//sw/device/lib/crypto/include:kmac_kdf.h"],
    deps = [
        ":integrity",
        ":keyblob",
        ":status",
        "//sw/device/lib/base:hardened_memory",
        "//sw/device/lib/base:math",
        "//sw/device/lib/crypto/drivers:kmac",
        "//sw/device/lib/crypto/drivers:rv_core_ibex",
        "//sw/device/lib/crypto/include:datatypes",
    ],
)

cc_library(
    name = "rsa",
    srcs = ["rsa.c"],
    hdrs = ["//sw/device/lib/crypto/include:rsa.h"],
    deps = [
        ":integrity",
        ":status",
        "//sw/device/lib/base:hardened_memory",
        "//sw/device/lib/crypto/drivers:entropy",
        "//sw/device/lib/crypto/drivers:rv_core_ibex",
        "//sw/device/lib/crypto/impl/rsa:rsa_encryption",
        "//sw/device/lib/crypto/impl/rsa:rsa_keygen",
        "//sw/device/lib/crypto/impl/rsa:rsa_signature",
        "//sw/device/lib/crypto/include:datatypes",
    ],
)

cc_library(
    name = "sha2",
    srcs = ["sha2.c"],
    hdrs = [
        "//sw/device/lib/crypto/include:sha2.h",
    ],
    target_compatible_with = [PAVONA_CPU],
    deps = [
        ":status",
        "//sw/device/lib/base:crc32",
        "//sw/device/lib/base:hardened",
        "//sw/device/lib/base:hardened_memory",
        "//sw/device/lib/crypto/drivers:hmac",
        "//sw/device/lib/crypto/drivers:rv_core_ibex",
        "//sw/device/lib/crypto/include:datatypes",
    ],
)

cc_library(
    name = "sha3",
    srcs = ["sha3.c"],
    hdrs = [
        "//sw/device/lib/crypto/include:sha3.h",
    ],
    target_compatible_with = [PAVONA_CPU],
    deps = [
        ":status",
        "//sw/device/lib/base:hardened",
        "//sw/device/lib/base:hardened_memory",
        "//sw/device/lib/crypto/drivers:kmac",
        "//sw/device/lib/crypto/drivers:rv_core_ibex",
        "//sw/device/lib/crypto/include:datatypes",
    ],
)

cc_library(
    name = "status",
    hdrs = [
        "status.h",
    ],
    # Turn debugging on only if the `crypto_status_debug` command-line option
    # is set.
    defines = select({
        ":crypto_status_debug": ["OTCRYPTO_STATUS_DEBUG"],
        "//conditions:default": [],
    }),
    deps = [
        "//sw/device/lib/base:status",
        "//sw/device/lib/crypto/include:datatypes",
    ],
)

cc_test(
    name = "status_unittest",
    srcs = ["status_unittest.cc"],
    deps = [
        ":status",
        "@googletest//:gtest_main",
    ],
)

# Status-code unit tests with debugging information always on.
cc_test(
    name = "status_debug_unittest",
    srcs = ["status_debug_unittest.cc"],
    defines = ["OTCRYPTO_STATUS_DEBUG"],
    deps = [
        ":status",
        "@googletest//:gtest_main",
    ],
)

cc_library(
    name = "hmac",
    srcs = ["hmac.c"],
    hdrs = ["//sw/device/lib/crypto/include:hmac.h"],
    target_compatible_with = [PAVONA_CPU],
    deps = [
        ":integrity",
        ":keyblob",
        ":sha2",
        "//sw/device/lib/base:crc32",
        "//sw/device/lib/base:hardened",
        "//sw/device/lib/base:hardened_memory",
        "//sw/device/lib/crypto/drivers:hmac",
        "//sw/device/lib/crypto/drivers:rv_core_ibex",
    ],
)

cc_library(
    name = "kmac",
    srcs = ["kmac.c"],
    hdrs = [
        "//sw/device/lib/crypto/include:kmac.h",
    ],
    deps = [
        ":integrity",
        ":keyblob",
        "//sw/device/lib/base:hardened",
        "//sw/device/lib/base:hardened_memory",
        "//sw/device/lib/crypto/drivers:kmac",
        "//sw/device/lib/crypto/drivers:rv_core_ibex",
    ],
)

_MLKEM_COMMON_DEPS = [
    "//sw/device/lib/base:hardened_memory",
    "//sw/device/lib/crypto/impl:integrity",
    "//sw/device/lib/crypto/impl:keyblob",
    "//sw/device/lib/crypto/impl:status",
    "//sw/device/lib/crypto/include:datatypes",
]

cc_library(
    name = "mlkem_native_backend",
    srcs = ["mlkem.c"],
    hdrs = ["//sw/device/lib/crypto/include:mlkem.h"],
    target_compatible_with = [PAVONA_CPU],
    deps = _MLKEM_COMMON_DEPS + [
        "//sw/device/lib/crypto/impl/mlkem/mlkem-native:mlkem_native",
    ],
)

cc_library(
    name = "mlkem_acc_backend",
    srcs = ["mlkem.c"],
    hdrs = ["//sw/device/lib/crypto/include:mlkem.h"],
    defines = ["ACC_HAS_PQC"],
    target_compatible_with = [PAVONA_CPU],
    deps = _MLKEM_COMMON_DEPS + [
        "//sw/device/lib/crypto/impl/mlkem/acc:mlkem_acc",
    ],
)

cc_library(
    name = "mlkem_acc_hardened_backend",
    srcs = ["mlkem.c"],
    hdrs = ["//sw/device/lib/crypto/include:mlkem.h"],
    defines = [
        "ACC_HAS_PQC",
        "ACC_MLKEM_HARDENED",
    ],
    target_compatible_with = [PAVONA_CPU],
    deps = _MLKEM_COMMON_DEPS + [
        "//sw/device/lib/crypto/impl/mlkem/acc:mlkem_acc_hardened",
    ],
)

cc_library(
    name = "mlkem",
    target_compatible_with = [PAVONA_CPU],
    deps = select({
        "//sw/device/lib/crypto/drivers:acc_pqc_hardened": [
            ":mlkem_acc_hardened_backend",
        ],
        "//sw/device/lib/crypto/drivers:acc_has_pqc": [":mlkem_acc_backend"],
        "//conditions:default": [":mlkem_native_backend"],
    }),
)

_MLDSA_COMMON_DEPS = [
    "//sw/device/lib/base:hardened_memory",
    "//sw/device/lib/crypto/impl:integrity",
    "//sw/device/lib/crypto/impl:keyblob",
    "//sw/device/lib/crypto/impl:sha2",
    "//sw/device/lib/crypto/impl:sha3",
    "//sw/device/lib/crypto/impl:status",
    "//sw/device/lib/crypto/include:datatypes",
]

cc_library(
    name = "mldsa_native_backend",
    srcs = ["mldsa.c"],
    hdrs = ["//sw/device/lib/crypto/include:mldsa.h"],
    target_compatible_with = [PAVONA_CPU],
    deps = _MLDSA_COMMON_DEPS + [
        "//sw/device/lib/crypto/impl/mldsa/mldsa-native:mldsa_native",
    ],
)

cc_library(
    name = "mldsa_acc_backend",
    srcs = ["mldsa.c"],
    hdrs = ["//sw/device/lib/crypto/include:mldsa.h"],
    defines = ["ACC_HAS_PQC"],
    target_compatible_with = [PAVONA_CPU],
    deps = _MLDSA_COMMON_DEPS + [
        "//sw/device/lib/crypto/impl/mldsa/acc:mldsa_acc",
    ],
)

cc_library(
    name = "mldsa_acc_hardened_backend",
    srcs = ["mldsa.c"],
    hdrs = ["//sw/device/lib/crypto/include:mldsa.h"],
    defines = [
        "ACC_HAS_PQC",
        "ACC_MLDSA_HARDENED",
    ],
    target_compatible_with = [PAVONA_CPU],
    deps = _MLDSA_COMMON_DEPS + [
        "//sw/device/lib/crypto/impl/mldsa/acc:mldsa_acc_hardened",
    ],
)

cc_library(
    name = "mldsa",
    target_compatible_with = [PAVONA_CPU],
    deps = select({
        "//sw/device/lib/crypto/drivers:acc_pqc_hardened": [
            ":mldsa_acc_hardened_backend",
        ],
        "//sw/device/lib/crypto/drivers:acc_has_pqc": [":mldsa_acc_backend"],
        "//conditions:default": [":mldsa_native_backend"],
    }),
)

cc_library(
    name = "x25519",
    srcs = ["x25519.c"],
    hdrs = ["//sw/device/lib/crypto/include:x25519.h"],
    target_compatible_with = [PAVONA_CPU],
    deps = [
        ":status",
        "//sw/device/lib/crypto/include:datatypes",
    ],
)
