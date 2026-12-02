# Copyright The mlkem-native project authors
# Copyright zeroRISC Inc.
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0

load("@rules_cc//cc:cc_library.bzl", "cc_library")

package(
    default_visibility = ["//visibility:public"],
    features = ["cryptolib_warnings"],
)

cc_library(
    name = "mlkem_native",
    srcs = [
        "mlkem_native_alloc.c",
        "mlkem_native_monobuild.c",
    ],
    hdrs = [
        "fips202_glue.h",
        "mlkem_native_alloc.h",
        "mlkem_native_config.h",
        "mlkem_native_monobuild.h",
    ],
    deps = [
        "//sw/device/lib/base:hardened",
        "//sw/device/lib/crypto/impl:sha3",
        "@mlkem_native//:mlkem_native_sources",
    ],
)
