# Copyright Konrad Jansen, Vincent Quentin Ulitzsch, Niclas Kuehnapfel
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0

load("//rules:linker.bzl", "ld_library")
load("//rules/pavona:cc.bzl", "pavona_binary")

package(default_visibility = ["//visibility:public"])

ld_library(
    name = "resiliator_fw_ld",
    script = "resiliator_fw.ld",
    deps = ["//sw/device:info_sections"],
)

# Build branchless and branching handling of the authentication result for
# comparison. The campaign uses the branchless variant. -O0 preserves the
# comparison's stack accesses.
# Use Egret's toolchain settings with the testbench's linker script.
[
    pavona_binary(
        name = "auth_check_" + variant + suffix,
        srcs = [
            "auth_check.c",
            "start.S",
            "//hw:resiliator_firmware_hdrs",
        ],
        copts = [
            "-O0",
            "-DVERDICT_" + variant.upper(),
            "-DRESILIATOR_ICACHE=" + icache,
        ],
        exec_env = ["//hw/top_egret:sim_verilator_base"],
        kind = "ram",
        linker_script = ":resiliator_fw_ld",
        deps = [
            "//sw/device/lib/base:csr",
            "//sw/device/lib/crt",
        ],
    )
    for variant in [
        "branchless",
        "branch",
    ]
    for suffix, icache in [
        ("", "1"),
        ("_no_icache", "0"),
    ]
]

# Raw firmware images linked at address zero.
[
    filegroup(
        name = "auth_check_" + variant + suffix + "_bin",
        srcs = [":auth_check_" + variant + suffix],
        output_group = "sim_verilator_binary",
    )
    for variant in [
        "branchless",
        "branch",
    ]
    for suffix in [
        "",
        "_no_icache",
    ]
]

# Convert binaries to $readmemh images, loaded via +firmware=.
[
    genrule(
        name = "auth_check_" + variant + suffix + "_hex",
        srcs = [
            ":auth_check_" + variant + suffix + "_bin",
            "//hw:resiliator_makehex",
        ],
        outs = ["auth_check_" + variant + suffix + ".hex"],
        cmd = ("python3 $(location //hw:resiliator_makehex) " +
               "$(location :auth_check_" + variant + suffix + "_bin) > $@"),
    )
    for variant in [
        "branchless",
        "branch",
    ]
    for suffix in [
        "",
        "_no_icache",
    ]
]

# Branchless firmware for the two fault injection campaigns.
alias(
    name = "auth_check_hex",
    actual = ":auth_check_branchless_hex",
)

alias(
    name = "auth_check_no_icache_hex",
    actual = ":auth_check_branchless_no_icache_hex",
)
