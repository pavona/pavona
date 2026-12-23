# Copyright lowRISC contributors (OpenTitan project).
# Copyright zeroRISC Inc.
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0

package(
    default_visibility = ["//visibility:public"],
    features = ["cryptolib_warnings"],
)

load(
    "//rules:cross_platform.bzl",
    "dual_cc_library",
    "dual_inputs",
)
load(
    "//rules:otp.bzl",
    "otp_image",
)
load(
    "//rules/pavona:defs.bzl",
    "DRAGONFLY_TEST_ENVS",
    "EGRET_TEST_ENVS",
    "fpga_params",
    "pavona_test",
    "qemu_params",
    "verilator_params",
)
load(
    "@bazel_skylib//lib:dicts.bzl",
    "dicts",
)
load("//hw/top:defs.bzl", "pavona_select_top")
load("//hw/top_dragonfly/data/otp:defs.bzl", "DRAGONFLY_STD_OTP_OVERLAYS_WITHOUT_SECRET_PARTITIONS")
load("//hw/top_egret/data/otp:defs.bzl", "EGRET_STD_OTP_OVERLAYS_WITHOUT_SECRET_PARTITIONS")

config_setting(
    name = "acc_has_pqc",
    define_values = {
        "acc_has_pqc": "true",
    },
)

config_setting(
    name = "acc_pqc_hardened",
    # Specialization of acc_has_pqc so PQC select()s resolve when both are set.
    define_values = {
        "acc_has_pqc": "true",
        "acc_pqc_hardened": "true",
    },
)

cc_library(
    name = "aes",
    srcs = ["aes.c"],
    hdrs = ["aes.h"],
    deps = [
        ":entropy",
        ":rv_core_ibex",
        "//hw/top:aes_c_regs",
        "//hw/top/dt:aes",
        "//sw/device/lib/base:abs_mmio",
        "//sw/device/lib/base:bitfield",
        "//sw/device/lib/base:crc32",
        "//sw/device/lib/base:hardened",
        "//sw/device/lib/base:hardened_memory",
        "//sw/device/lib/base:macros",
        "//sw/device/lib/crypto/impl:status",
    ],
)

cc_library(
    name = "aes_gcm",
    srcs = ["aes_gcm.c"],
    hdrs = ["aes_gcm.h"],
    deps = [
        ":aes",
        ":entropy",
        ":rv_core_ibex",
        "//hw/top:aes_c_regs",
        "//hw/top/dt:aes",
        "//sw/device/lib/base:abs_mmio",
        "//sw/device/lib/base:bitfield",
        "//sw/device/lib/base:hardened",
        "//sw/device/lib/base:hardened_memory",
        "//sw/device/lib/base:macros",
        "//sw/device/lib/base:memory",
        "//sw/device/lib/crypto/impl:status",
    ],
)

pavona_test(
    name = "aes_gcm_test",
    srcs = ["aes_gcm_test.c"],
    exec_env = dicts.add(
        DRAGONFLY_TEST_ENVS,
        EGRET_TEST_ENVS,
    ),
    verilator = verilator_params(
        timeout = "eternal",
    ),
    deps = [
        ":aes",
        ":aes_gcm",
        ":entropy",
        "//hw/top:aes_c_regs",
        "//hw/top/dt:aes",
        "//sw/device/lib/base:abs_mmio",
        "//sw/device/lib/base:macros",
        "//sw/device/lib/base:memory",
        "//sw/device/lib/crypto/impl:status",
        "//sw/device/lib/runtime:log",
        "//sw/device/lib/testing/test_framework:check",
        "//sw/device/lib/testing/test_framework:ottf_main",
        "//sw/device/tests/crypto:aes_gcm_hw_testvectors",
    ],
)

pavona_test(
    name = "aes_test",
    srcs = ["aes_test.c"],
    exec_env = EGRET_TEST_ENVS,
    verilator = verilator_params(
        timeout = "long",
    ),
    deps = [
        ":aes",
        "//sw/device/lib/base:macros",
        "//sw/device/lib/base:memory",
        "//sw/device/lib/crypto/impl:status",
        "//sw/device/lib/testing/test_framework:check",
        "//sw/device/lib/testing/test_framework:ottf_main",
    ],
)

cc_library(
    name = "keymgr",
    srcs = ["keymgr.c"],
    hdrs = [
        "keymgr.h",
    ],
    deps = [
        ":entropy",
        ":rv_core_ibex",
        "//hw/top:keymgr_c_regs",
        "//hw/top/dt:keymgr",
        "//sw/device/lib/base:abs_mmio",
        "//sw/device/lib/base:bitfield",
        "//sw/device/lib/base:hardened_memory",
        "//sw/device/lib/base:macros",
        "//sw/device/lib/crypto/impl:status",
        "//sw/device/lib/runtime:hart",
    ],
)

pavona_test(
    name = "keymgr_test",
    srcs = ["keymgr_test.c"],
    broken = fpga_params(tags = ["broken"]),
    exec_env = dicts.add(
        EGRET_TEST_ENVS,
        {
            # FIXME broken in sival ROM_EXT, remove these lines when fixed. See #21706.
            "//hw/top_egret:fpga_cw310_sival_rom_ext": "broken",
            "//hw/top_egret:fpga_cw340_sival_rom_ext": "broken",
        },
    ),
    qemu = qemu_params(
        globals = {
            # Test uses rstmgr, keep running on fatal resets:
            "ot-rstmgr.fatal_reset": 0,
        },
    ),
    verilator = verilator_params(
        timeout = "long",
    ),
    deps = [
        ":keymgr",
        "//sw/device/lib/base:macros",
        "//sw/device/lib/base:memory",
        "//sw/device/lib/crypto/impl:status",
        "//sw/device/lib/testing:keymgr_testutils",
        "//sw/device/lib/testing/test_framework:check",
        "//sw/device/lib/testing/test_framework:ottf_main",
    ],
)

cc_library(
    name = "keymgr_dpe",
    srcs = ["keymgr_dpe.c"],
    hdrs = [
        "keymgr_dpe.h",
    ],
    deps = [
        ":entropy",
        ":rv_core_ibex",
        "//hw/top:keymgr_dpe_c_regs",
        "//hw/top/dt:keymgr_dpe",
        "//sw/device/lib/base:abs_mmio",
        "//sw/device/lib/base:bitfield",
        "//sw/device/lib/base:hardened_memory",
        "//sw/device/lib/base:macros",
        "//sw/device/lib/crypto/impl:status",
        "//sw/device/lib/runtime:hart",
    ],
)

otp_image(
    name = "otp_img_keymgr_test",
    src = pavona_select_top(
        {
            "egret": "//hw/top_egret/data/otp:otp_json_rma",
            "dragonfly": "//hw/top_dragonfly/data/otp:otp_json_rma",
        },
        None,
    ),
    overlays = pavona_select_top(
        {
            "egret": EGRET_STD_OTP_OVERLAYS_WITHOUT_SECRET_PARTITIONS + [
                "@//hw/top_egret/data/otp:otp_json_secret0",
                "@//hw/top_egret/data/otp:otp_json_secret1",
                "@//hw/top_egret/data/otp:otp_json_secret2",
            ],
            "dragonfly": DRAGONFLY_STD_OTP_OVERLAYS_WITHOUT_SECRET_PARTITIONS + [
                "@//hw/top_dragonfly/data/otp:otp_json_secret0",
                "@//hw/top_dragonfly/data/otp:otp_json_secret1",
                "@//hw/top_dragonfly/data/otp:otp_json_secret2",
                "@//hw/top_dragonfly/data/otp:otp_json_secret3",
            ],
        },
        None,
    ),
)

pavona_test(
    name = "keymgr_dpe_test",
    srcs = ["keymgr_dpe_test.c"],
    exec_env = DRAGONFLY_TEST_ENVS,
    qemu = qemu_params(
        globals = {
            # Test uses rstmgr, keep running on fatal resets:
            "ot-rstmgr.fatal_reset": 0,
        },
    ),
    verilator = verilator_params(
        timeout = "long",
        otp = ":otp_img_keymgr_test",
    ),
    deps = [
        ":keymgr_dpe",
        "//sw/device/lib/base:macros",
        "//sw/device/lib/base:memory",
        "//sw/device/lib/crypto/impl:status",
        "//sw/device/lib/testing:keymgr_dpe_testutils",
        "//sw/device/lib/testing/test_framework:check",
        "//sw/device/lib/testing/test_framework:ottf_main",
    ],
)

dual_cc_library(
    name = "kmac",
    srcs = dual_inputs(
        device = ["kmac.c"],
        host = ["mock_kmac.cc"],
    ),
    hdrs = [
        "kmac.h",
        "//sw/device/lib/crypto/include:datatypes.h",
    ],
    deps = dual_inputs(
        device = [
            ":entropy",
            ":rv_core_ibex",
            "//hw/top:kmac_c_regs",
            "//hw/top/dt:kmac",
            "//sw/device/lib/base:abs_mmio",
            "//sw/device/lib/base:bitfield",
            "//sw/device/lib/base:hardened_memory",
            "//sw/device/lib/base:macros",
        ],
        shared = [
            "//sw/device/lib/base:hardened",
            "//sw/device/lib/crypto/impl:status",
        ],
    ),
)

dual_cc_library(
    name = "entropy",
    srcs = dual_inputs(
        device = ["entropy.c"],
        host = ["mock_entropy.cc"],
    ),
    hdrs = ["entropy.h"],
    deps = dual_inputs(
        device = [
            "//hw/top:csrng_c_regs",
            "//hw/top:edn_c_regs",
            "//hw/top:entropy_src_c_regs",
            "//hw/top/dt:csrng",
            "//hw/top/dt:entropy_src",
            "//hw/top/dt:edn",
            "//sw/device/lib/base:abs_mmio",
            "//sw/device/lib/base:bitfield",
            "//sw/device/lib/base:hardened",
            "//sw/device/lib/base:hardened_memory",
            "//sw/device/lib/base:macros",
            "//sw/device/lib/base:math",
            "//sw/device/lib/base:memory",
        ],
        shared = [
            "//sw/device/lib/crypto/impl:status",
        ],
    ),
)

cc_library(
    name = "entropy_kat",
    srcs = ["entropy_kat.c"],
    hdrs = ["entropy_kat.h"],
    deps = [
        ":entropy",
        "//hw/top:csrng_c_regs",
        "//hw/top/dt:csrng",
        "//sw/device/lib/base:abs_mmio",
        "//sw/device/lib/base:bitfield",
        "//sw/device/lib/base:macros",
        "//sw/device/lib/base:memory",
        "//sw/device/lib/base:status",
        "//sw/device/lib/runtime:log",
    ],
)

pavona_test(
    name = "entropy_test",
    srcs = ["entropy_test.c"],
    exec_env = EGRET_TEST_ENVS,
    verilator = verilator_params(
        timeout = "long",
    ),
    deps = [
        ":entropy",
        ":entropy_kat",
        "//hw/top/dt:acc",
        "//sw/device/lib/base:macros",
        "//sw/device/lib/base:memory",
        "//sw/device/lib/dif:acc",
        "//sw/device/lib/testing/test_framework:check",
        "//sw/device/lib/testing/test_framework:ottf_main",
        "//sw/device/tests:acc_randomness_impl",
    ],
)

cc_library(
    name = "hmac",
    srcs = ["hmac.c"],
    hdrs = ["hmac.h"],
    deps = [
        ":entropy",
        ":rv_core_ibex",
        "//hw/top:hmac_c_regs",
        "//hw/top/dt:hmac",
        "//sw/device/lib/base:abs_mmio",
        "//sw/device/lib/base:bitfield",
        "//sw/device/lib/base:crc32",
        "//sw/device/lib/base:hardened",
        "//sw/device/lib/base:hardened_memory",
        "//sw/device/lib/base:macros",
        "//sw/device/lib/base:memory",
        "//sw/device/lib/crypto/impl:status",
    ],
)

dual_cc_library(
    name = "rv_core_ibex",
    srcs = dual_inputs(
        device = ["rv_core_ibex.c"],
        host = ["mock_rv_core_ibex.cc"],
    ),
    hdrs = dual_inputs(
        shared = ["rv_core_ibex.h"],
    ),
    deps = dual_inputs(
        device = [
            "//hw/top/dt:rv_core_ibex",
            "//hw/top:rv_core_ibex_c_regs",
            "//sw/device/lib/base:abs_mmio",
            "//sw/device/lib/base:csr",
            "//sw/device/lib/base:hardened_memory",
            "//sw/device/lib/base:random_order",
        ],
        shared = [
            "//sw/device/lib/base:hardened",
            "//sw/device/lib/crypto/impl:status",
        ],
    ),
)

pavona_test(
    name = "rv_core_ibex_test",
    srcs = ["rv_core_ibex_test.c"],
    exec_env = EGRET_TEST_ENVS,
    verilator = verilator_params(
        timeout = "long",
    ),
    deps = [
        ":rv_core_ibex",
        "//hw/top:rv_core_ibex_c_regs",
        "//sw/device/lib/base:bitfield",
        "//sw/device/lib/base:csr",
        "//sw/device/lib/base:status",
        "//sw/device/lib/runtime:log",
        "//sw/device/lib/testing/test_framework:check",
        "//sw/device/lib/testing/test_framework:ottf_main",
    ],
)

cc_library(
    name = "acc",
    srcs = ["acc.c"],
    hdrs = ["acc.h"],
    deps = [
        ":entropy",
        "//hw/top:acc_c_regs",
        "//hw/top/dt:acc",
        "//sw/device/lib/base:abs_mmio",
        "//sw/device/lib/base:bitfield",
        "//sw/device/lib/base:crc32",
        "//sw/device/lib/base:hardened",
        "//sw/device/lib/base:random_order",
        "//sw/device/lib/crypto/impl:status",
    ],
)
