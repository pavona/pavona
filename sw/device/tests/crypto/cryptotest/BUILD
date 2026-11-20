# Copyright lowRISC contributors (OpenTitan project).
# Copyright zeroRISC Inc.
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0

load(":cryptotest.bzl", "FIRMWARE_DEPS", "cryptotest")

package(
    default_visibility = ["//visibility:public"],
    features = ["cryptolib_base_warnings"],
)

filegroup(
    name = "doc_files",
    srcs = glob(["**/*.md"]),
)

[
    cryptotest(
        name = "aes_{}_kat".format(mode),
        extra_exec_envs = {
            "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
        },
        slow_test = True,
        test_args = "--aes-json=\"$(rootpath //sw/host/cryptotest/testvectors/data:acvp_aes_{}_json)\"".format(mode),
        test_harness = "//sw/host/tests/crypto/aes_nist_kat:harness",
        test_vectors = ["//sw/host/cryptotest/testvectors/data:acvp_aes_{}_json".format(mode)],
    )
    for mode in ("cbc", "cfb128", "ctr", "ecb", "ofb")
]

AES_GCM_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:acvp_aes_gcm_json",
    "//sw/host/cryptotest/testvectors/data:wycheproof_aes_gcm_json",
]

AES_GCM_TESTVECTOR_ARGS = " ".join([
    "--aes-gcm-json=\"$(rootpath {})\"".format(target)
    for target in AES_GCM_TESTVECTOR_TARGETS
])

cryptotest(
    name = "aes_gcm_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    test_args = AES_GCM_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/aes_gcm_nist_kat:harness",
    test_vectors = AES_GCM_TESTVECTOR_TARGETS,
)

AES_KWP_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:acvp_aes_kwp_json",
    "//sw/host/cryptotest/testvectors/data:wycheproof_aes_kwp_json",
]

AES_KWP_TESTVECTOR_ARGS = " ".join([
    "--aes-kwp-json=\"$(rootpath {})\"".format(target)
    for target in AES_KWP_TESTVECTOR_TARGETS
])

cryptotest(
    name = "aes_kwp_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    slow_test = True,
    test_args = AES_KWP_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/aes_kwp_kat:harness",
    test_vectors = AES_KWP_TESTVECTOR_TARGETS,
)

MLKEM_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:acvp_mlkem_keygen_json",
    "//sw/host/cryptotest/testvectors/data:acvp_mlkem_encap_decap_json",
] + [
    "//sw/host/cryptotest/testvectors/data:wycheproof_mlkem_{}_{}_json".format(pset, test_type)
    for pset in ("512", "768", "1024")
    for test_type in ("keygen", "encaps", "decaps", "keygen_decaps")
]

MLKEM_TESTVECTOR_ARGS = " ".join([
    "--mlkem-json=\"$(rootpath {})\"".format(target)
    for target in MLKEM_TESTVECTOR_TARGETS
])

cryptotest(
    name = "mlkem_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    slow_test = True,
    test_args = MLKEM_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/mlkem_kat:harness",
    test_vectors = MLKEM_TESTVECTOR_TARGETS,
)

# Same as mlkem_kat but with the hardened ACC ML-KEM backend baked into the
# firmware, so the PQC CW340 job runs both variants without a second build.
cryptotest(
    name = "mlkem_kat_hardened",
    exec_env = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    firmware_deps = [
        d
        for d in FIRMWARE_DEPS
        if d != "//sw/device/tests/crypto/cryptotest/firmware:mlkem"
    ] + ["//sw/device/tests/crypto/cryptotest/firmware:mlkem_hardened"],
    slow_test = True,
    test_args = MLKEM_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/mlkem_kat:harness",
    test_vectors = MLKEM_TESTVECTOR_TARGETS,
)

MLDSA_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:acvp_mldsa_keygen_json",
    "//sw/host/cryptotest/testvectors/data:acvp_mldsa_siggen_json",
    "//sw/host/cryptotest/testvectors/data:acvp_mldsa_sigver_json",
] + [
    "//sw/host/cryptotest/testvectors/data:wycheproof_mldsa_{}_{}_json".format(pset, test_type)
    for pset in ("44", "65", "87")
    for test_type in ("verify", "sign_seed", "sign_noseed")
]

MLDSA_TESTVECTOR_ARGS = " ".join([
    "--mldsa-json=\"$(rootpath {})\"".format(target)
    for target in MLDSA_TESTVECTOR_TARGETS
])

cryptotest(
    name = "mldsa_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    slow_test = True,
    test_args = MLDSA_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/mldsa_kat:harness",
    test_vectors = MLDSA_TESTVECTOR_TARGETS,
)

# Same as mldsa_kat but with the hardened ACC ML-DSA backend baked into the
# firmware, so the PQC CW340 job runs both variants without a second build.
cryptotest(
    name = "mldsa_kat_hardened",
    exec_env = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    firmware_deps = [
        d
        for d in FIRMWARE_DEPS
        if d != "//sw/device/tests/crypto/cryptotest/firmware:mldsa"
    ] + ["//sw/device/tests/crypto/cryptotest/firmware:mldsa_hardened"],
    slow_test = True,
    test_args = MLDSA_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/mldsa_kat:harness",
    test_vectors = MLDSA_TESTVECTOR_TARGETS,
)

ECDSA_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:wycheproof_ecdsa_{}.json".format(config)
    for config in [
        "p256_sha256",
        "p256_sha512",
        "p256_sha3_256",
        "p256_sha3_512",
        "p384_sha384",
        "p384_sha512",
        "p384_sha3_384",
        "p384_sha3_512",
    ]
] + [
    "//sw/host/cryptotest/testvectors/data:acvp_ecdsa_siggen_json",
    "//sw/host/cryptotest/testvectors/data:acvp_ecdsa_sigver_json",
] + [
    "//sw/host/cryptotest/testvectors/data:random_ecdsa_{}".format(random_target)
    for random_target in [
        "p256_sha256",
        "p256_sha384",
        "p256_sha512",
        "p256_sha3_256",
        "p256_sha3_384",
        "p256_sha3_512",
        "p384_sha384",
        "p384_sha512",
        "p384_sha3_384",
        "p384_sha3_512",
    ]
]

ECDSA_TESTVECTOR_ARGS = " ".join([
    "--ecdsa-json=\"$(rootpath {})\"".format(target)
    for target in ECDSA_TESTVECTOR_TARGETS
])

cryptotest(
    name = "ecdsa_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    slow_test = True,
    test_args = ECDSA_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/ecdsa_kat:harness",
    test_vectors = ECDSA_TESTVECTOR_TARGETS,
)

ECDH_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:wycheproof_ecdh_{}".format(mode)
    for mode in [
        "p256",
        "p384",
    ]
] + [
    "//sw/host/cryptotest/testvectors/data:nist_cavp_ecdh_sp_800_56a_json",
]

ECDH_TESTVECTOR_ARGS = " ".join([
    "--ecdh-json=\"$(rootpath {})\"".format(target)
    for target in ECDH_TESTVECTOR_TARGETS
])

cryptotest(
    name = "ecdh_kat",
    slow_test = True,
    test_args = ECDH_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/ecdh_kat:harness",
    test_vectors = ECDH_TESTVECTOR_TARGETS,
)

SHA256_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:acvp_sha2_256_json",
]

SHA256_TESTVECTOR_ARGS = " ".join([
    "--hash-json=\"$(rootpath {})\"".format(target)
    for target in SHA256_TESTVECTOR_TARGETS
])

cryptotest(
    name = "sha256_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    slow_test = True,
    test_args = SHA256_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/hash_kat:harness",
    test_vectors = SHA256_TESTVECTOR_TARGETS,
)

SHA384_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:acvp_sha2_384_json",
]

SHA384_TESTVECTOR_ARGS = " ".join([
    "--hash-json=\"$(rootpath {})\"".format(target)
    for target in SHA384_TESTVECTOR_TARGETS
])

cryptotest(
    name = "sha384_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    slow_test = True,
    test_args = SHA384_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/hash_kat:harness",
    test_vectors = SHA384_TESTVECTOR_TARGETS,
)

SHA512_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:acvp_sha2_512_json",
]

SHA512_TESTVECTOR_ARGS = " ".join([
    "--hash-json=\"$(rootpath {})\"".format(target)
    for target in SHA512_TESTVECTOR_TARGETS
])

cryptotest(
    name = "sha512_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    slow_test = True,
    test_args = SHA512_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/hash_kat:harness",
    test_vectors = SHA512_TESTVECTOR_TARGETS,
)

SHA3_224_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:acvp_sha3_224_json",
]

SHA3_224_TESTVECTOR_ARGS = " ".join([
    "--hash-json=\"$(rootpath {})\"".format(target)
    for target in SHA3_224_TESTVECTOR_TARGETS
])

cryptotest(
    name = "sha3_224_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    slow_test = True,
    test_args = SHA3_224_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/hash_kat:harness",
    test_vectors = SHA3_224_TESTVECTOR_TARGETS,
)

SHA3_256_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:acvp_sha3_256_json",
]

SHA3_256_TESTVECTOR_ARGS = " ".join([
    "--hash-json=\"$(rootpath {})\"".format(target)
    for target in SHA3_256_TESTVECTOR_TARGETS
])

cryptotest(
    name = "sha3_256_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    slow_test = True,
    test_args = SHA3_256_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/hash_kat:harness",
    test_vectors = SHA3_256_TESTVECTOR_TARGETS,
)

SHA3_384_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:acvp_sha3_384_json",
]

SHA3_384_TESTVECTOR_ARGS = " ".join([
    "--hash-json=\"$(rootpath {})\"".format(target)
    for target in SHA3_384_TESTVECTOR_TARGETS
])

cryptotest(
    name = "sha3_384_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    slow_test = True,
    test_args = SHA3_384_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/hash_kat:harness",
    test_vectors = SHA3_384_TESTVECTOR_TARGETS,
)

SHA3_512_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:acvp_sha3_512_json",
]

SHA3_512_TESTVECTOR_ARGS = " ".join([
    "--hash-json=\"$(rootpath {})\"".format(target)
    for target in SHA3_512_TESTVECTOR_TARGETS
])

cryptotest(
    name = "sha3_512_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    slow_test = True,
    test_args = SHA3_512_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/hash_kat:harness",
    test_vectors = SHA3_512_TESTVECTOR_TARGETS,
)

SHAKE128_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:acvp_shake_128_json",
]

SHAKE128_TESTVECTOR_ARGS = " ".join([
    "--hash-json=\"$(rootpath {})\"".format(target)
    for target in SHAKE128_TESTVECTOR_TARGETS
])

cryptotest(
    name = "shake128_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    slow_test = True,
    test_args = SHAKE128_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/hash_kat:harness",
    test_vectors = SHAKE128_TESTVECTOR_TARGETS,
)

SHAKE256_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:acvp_shake_256_json",
]

SHAKE256_TESTVECTOR_ARGS = " ".join([
    "--hash-json=\"$(rootpath {})\"".format(target)
    for target in SHAKE256_TESTVECTOR_TARGETS
])

cryptotest(
    name = "shake256_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    slow_test = True,
    test_args = SHAKE256_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/hash_kat:harness",
    test_vectors = SHAKE256_TESTVECTOR_TARGETS,
)

CSHAKE_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:cshake_nist_example_values_json",
]

CSHAKE_TESTVECTOR_ARGS = " ".join([
    "--hash-json=\"$(rootpath {})\"".format(target)
    for target in CSHAKE_TESTVECTOR_TARGETS
])

cryptotest(
    name = "cshake_kat",
    slow_test = True,
    test_args = CSHAKE_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/hash_kat:harness",
    test_vectors = CSHAKE_TESTVECTOR_TARGETS,
)

DRBG_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:acvp_ctr_drbg_json",
]

DRBG_TESTVECTOR_ARGS = " ".join([
    "--drbg-json=\"$(rootpath {})\"".format(target)
    for target in DRBG_TESTVECTOR_TARGETS
])

cryptotest(
    name = "drbg_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    test_args = DRBG_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/drbg_kat:harness",
    test_vectors = DRBG_TESTVECTOR_TARGETS,
)

HMAC_SHA256_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:acvp_hmac_sha2_256_json",
    "//sw/host/cryptotest/testvectors/data:wycheproof_hmac_sha256.json",
] + [
    "//sw/host/cryptotest/testvectors/data:random_hmac_64_sha256",
    "//sw/host/cryptotest/testvectors/data:random_hmac_512_sha256",
    "//sw/host/cryptotest/testvectors/data:random_hmac_520_sha256",
]

HMAC_SHA256_TESTVECTOR_ARGS = " ".join([
    "--hmac-json=\"$(rootpath {})\"".format(target)
    for target in HMAC_SHA256_TESTVECTOR_TARGETS
])

cryptotest(
    name = "hmac_sha256_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    slow_test = True,
    test_args = HMAC_SHA256_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/hmac_kat:harness",
    test_vectors = HMAC_SHA256_TESTVECTOR_TARGETS,
)

HMAC_SHA384_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:acvp_hmac_sha2_384_json",
    "//sw/host/cryptotest/testvectors/data:wycheproof_hmac_sha384.json",
] + [
    "//sw/host/cryptotest/testvectors/data:random_hmac_64_sha384",
    "//sw/host/cryptotest/testvectors/data:random_hmac_1024_sha384",
    "//sw/host/cryptotest/testvectors/data:random_hmac_1032_sha384",
]

HMAC_SHA384_TESTVECTOR_ARGS = " ".join([
    "--hmac-json=\"$(rootpath {})\"".format(target)
    for target in HMAC_SHA384_TESTVECTOR_TARGETS
])

cryptotest(
    name = "hmac_sha384_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    slow_test = True,
    test_args = HMAC_SHA384_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/hmac_kat:harness",
    test_vectors = HMAC_SHA384_TESTVECTOR_TARGETS,
)

HMAC_SHA512_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:acvp_hmac_sha2_512_json",
    "//sw/host/cryptotest/testvectors/data:wycheproof_hmac_sha512.json",
] + [
    "//sw/host/cryptotest/testvectors/data:random_hmac_64_sha512",
    "//sw/host/cryptotest/testvectors/data:random_hmac_1024_sha512",
    "//sw/host/cryptotest/testvectors/data:random_hmac_1032_sha512",
]

HMAC_SHA512_TESTVECTOR_ARGS = " ".join([
    "--hmac-json=\"$(rootpath {})\"".format(target)
    for target in HMAC_SHA512_TESTVECTOR_TARGETS
])

cryptotest(
    name = "hmac_sha512_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    slow_test = True,
    test_args = HMAC_SHA512_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/hmac_kat:harness",
    test_vectors = HMAC_SHA512_TESTVECTOR_TARGETS,
)

HKDF_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:acvp_kda_hkdf_json",
]

HKDF_TESTVECTOR_ARGS = " ".join([
    "--hkdf-json=\"$(rootpath {})\"".format(target)
    for target in HKDF_TESTVECTOR_TARGETS
])

cryptotest(
    name = "hkdf_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    test_args = HKDF_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/hkdf_kat:harness",
    test_vectors = HKDF_TESTVECTOR_TARGETS,
)

KDF_HMAC_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:acvp_kdf_hmac_json",
]

KDF_HMAC_TESTVECTOR_ARGS = " ".join([
    "--kdf-hmac-json=\"$(rootpath {})\"".format(target)
    for target in KDF_HMAC_TESTVECTOR_TARGETS
])

cryptotest(
    name = "kdf_hmac_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    test_args = KDF_HMAC_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/kdf_hmac_kat:harness",
    test_vectors = KDF_HMAC_TESTVECTOR_TARGETS,
)

cryptotest(
    name = "kdf_kmac_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    test_args = "--kdf-kmac-json=\"$(rootpath //sw/host/cryptotest/testvectors/data:acvp_kdf_kmac_json)\"",
    test_harness = "//sw/host/tests/crypto/kdf_kmac_kat:harness",
    test_vectors = ["//sw/host/cryptotest/testvectors/data:acvp_kdf_kmac_json"],
)

KMAC_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:wycheproof_kmac_{}.json".format(config)
    for config in [
        "128",
        "256",
    ]
]

KMAC_TESTVECTOR_ARGS = " ".join([
    "--kmac-json=\"$(rootpath {})\"".format(target)
    for target in KMAC_TESTVECTOR_TARGETS
])

cryptotest(
    name = "kmac_kat",
    slow_test = True,
    test_args = KMAC_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/kmac_kat:harness",
    test_vectors = KMAC_TESTVECTOR_TARGETS,
)

ED25519_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:acvp_eddsa_sigver_json",
    "//sw/host/cryptotest/testvectors/data:acvp_eddsa_siggen_json",
    "//sw/host/cryptotest/testvectors/data:wycheproof_ed25519_json",
]

ED25519_TESTVECTOR_ARGS = " ".join([
    "--ed25519-json=\"$(rootpath {})\"".format(target)
    for target in ED25519_TESTVECTOR_TARGETS
])

cryptotest(
    name = "ed25519_kat",
    slow_test = True,
    test_args = ED25519_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/ed25519_kat:harness",
    test_vectors = ED25519_TESTVECTOR_TARGETS,
)

SPHINCSPLUS_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:{}".format(target)
    for target in [
        "rsp_sphincsplus_sha256_128s_simple_json",
    ]
]

SPHINCSPLUS_TESTVECTOR_ARGS = " ".join([
    "--sphincsplus-json=\"$(rootpath {})\"".format(target)
    for target in SPHINCSPLUS_TESTVECTOR_TARGETS
])

cryptotest(
    name = "sphincsplus_kat",
    slow_test = True,
    test_args = SPHINCSPLUS_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/sphincsplus_kat:harness",
    test_vectors = SPHINCSPLUS_TESTVECTOR_TARGETS,
)

# Use the following command to run the entire test suite in a given target:
# $ export OT_EXEC_ENV=silicon_owner_sival_rom_ext
# $ bazel test --//signing:token=//signing/tokens:cloud_kms \
#    --cache_test_results=no --test_output=errors --local_test_jobs=1 \
#    --build_tag_filters=${OT_EXEC_ENV} \
#    --test_tag_filters=${OT_EXEC_ENV}  \
#    --test_output=errors \
#     //sw/device/tests/crypto/cryptotest:crypto_kat_test_suite
test_suite(
    name = "crypto_kat_test_suite",
    tests = [
        ":aes_cbc_kat",
        ":aes_cfb128_kat",
        ":aes_ctr_kat",
        ":aes_ecb_kat",
        ":aes_gcm_kat",
        ":aes_kwp_kat",
        ":aes_ofb_kat",
        ":cshake_kat",
        ":drbg_kat",
        ":ecdh_kat",
        ":ecdsa_kat",
        ":ed25519_kat",
        ":hkdf_kat",
        ":hmac_sha256_kat",
        ":hmac_sha384_kat",
        ":hmac_sha512_kat",
        ":kdf_hmac_kat",
        ":kdf_kmac_kat",
        ":kmac_kat",
        ":mldsa_kat",
        ":mlkem_kat",
        ":rsa_kat",
        ":sha256_kat",
        ":sha384_kat",
        ":sha3_224_kat",
        ":sha3_256_kat",
        ":sha3_384_kat",
        ":sha3_512_kat",
        ":sha512_kat",
        ":shake128_kat",
        ":shake256_kat",
        ":sphincsplus_kat",
    ],
)

WYCHEPROOF_RSA_OAEP_SUFFIXES = {
    2048: [
        "sha256_mgf1sha256",
        "sha384_mgf1sha384",
        "sha512_mgf1sha512",
    ],
    3072: [
        "sha256_mgf1sha256",
        "sha512_mgf1sha512",
    ],
    4096: [
        "sha256_mgf1sha256",
        "sha512_mgf1sha512",
    ],
}

WYCHEPROOF_RSA_PKCS1_15_SUFFIXES = {
    2048: [
        "sha256",
        "sha384",
        "sha512",
        "sha3_224",
        "sha3_256",
        "sha3_384",
        "sha3_512",
    ],
    3072: [
        "sha256",
        "sha384",
        "sha512",
        "sha3_256",
        "sha3_384",
        "sha3_512",
    ],
    4096: [
        "sha256",
        "sha384",
        "sha512",
    ],
}

WYCHEPROOF_RSA_PSS_SUFFIXES = {
    2048: [
        # TODO uncomment if RSA supports salt_length != hash_digest_length
        # "sha256_mgf1_0",
        "sha256_mgf1_32",
        "sha384_mgf1_48",
    ],
    3072: [
        "sha256_mgf1_32",
        # TODO uncomment if RSA supports SHAKE
        # "shake128",
    ],
    4096: [
        "sha256_mgf1_32",
        "sha384_mgf1_48",
        # TODO uncomment if RSA supports salt_length != hash_digest_length
        # "sha512_mgf1_32",
        "sha512_mgf1_64",
        # TODO uncomment if RSA supports SHAKE
        # "shake256",
    ],
}

RSA_TESTVECTOR_TARGETS = [
    "//sw/host/cryptotest/testvectors/data:wycheproof_rsa_{}_{}_{}_json".format(
        padding_mode,
        security_level,
        wy_suffix,
    )
    for security_level in [
        2048,
        3072,
        4096,
    ]
    for padding_mode, wy_padding_mode, operation, suffixes in [
        (
            "oaep",
            "oaep",
            "decrypt",
            WYCHEPROOF_RSA_OAEP_SUFFIXES[security_level],
        ),
        (
            "pkcs1_1.5",
            "signature",
            "verify",
            WYCHEPROOF_RSA_PKCS1_15_SUFFIXES[security_level],
        ),
        (
            "pss",
            "pss",
            "verify",
            WYCHEPROOF_RSA_PSS_SUFFIXES[security_level],
        ),
    ]
    for wy_suffix in suffixes
] + [
    "//sw/host/cryptotest/testvectors/data:acvp_rsa_sigver_json",
] + [
    "//sw/host/cryptotest/testvectors/data:nist_cavp_rsa_{}_{}_json".format(
        padding_mode,
        operation,
    )
    for padding_mode in [
        "pkcs1_1.5",
        "pss",
    ]
    for operation in [
        "sign",
        "verify",
    ]
]

RSA_TESTVECTOR_ARGS = " ".join([
    "--rsa-json=\"$(rootpath {})\"".format(target)
    for target in RSA_TESTVECTOR_TARGETS
])

cryptotest(
    name = "rsa_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    slow_test = True,
    test_args = RSA_TESTVECTOR_ARGS,
    test_harness = "//sw/host/tests/crypto/rsa_kat:harness",
    test_vectors = RSA_TESTVECTOR_TARGETS,
)

cryptotest(
    name = "rsa_keygen_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    manual = True,
    test_args = "--timeout=1200s --rsa-json=\"$(rootpath //sw/host/cryptotest/testvectors/data:acvp_rsa_keygen_json)\"",
    test_harness = "//sw/host/tests/crypto/rsa_kat:harness",
    test_vectors = ["//sw/host/cryptotest/testvectors/data:acvp_rsa_keygen_json"],
)

cryptotest(
    name = "rsa_siggen_kat",
    extra_exec_envs = {
        "//hw/top_egret:fpga_cw340_pqc_test_rom": "fpga_cw340",
    },
    manual = True,
    test_args = "--timeout=1200s --rsa-json=\"$(rootpath //sw/host/cryptotest/testvectors/data:acvp_rsa_siggen_json)\"",
    test_harness = "//sw/host/tests/crypto/rsa_kat:harness",
    test_vectors = ["//sw/host/cryptotest/testvectors/data:acvp_rsa_siggen_json"],
)
