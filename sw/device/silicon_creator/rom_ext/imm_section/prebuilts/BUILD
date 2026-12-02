# Copyright lowRISC contributors (OpenTitan project).
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0

load("@rules_cc//cc:cc_import.bzl", "cc_import")

package(default_visibility = ["//visibility:public"])

exports_files(["README.md"])

cc_import(
    name = "nop_imm_section",
    objects = ["nop.o"],
    alwayslink = 1,
)
