# Copyright lowRISC contributors (OpenTitan project).
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0

package(default_visibility = ["//visibility:public"])

load("@rules_cc//cc:cc_library.bzl", "cc_library")
load("//rules/pavona:defs.bzl", "PAVONA_CPU")

cc_library(
    name = "crt",
    srcs = ["crt.S"],
    target_compatible_with = [PAVONA_CPU],
)
