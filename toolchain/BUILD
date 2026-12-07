# Copyright lowRISC contributors (OpenTitan project).
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0

load("@bazel_skylib//rules:copy_directory.bzl", "copy_directory")
load("@rules_cc//cc/toolchains:actions.bzl", "cc_action_type")
load("@rules_cc//cc/toolchains:args.bzl", "cc_args")
load("@rules_cc//cc/toolchains:args_list.bzl", "cc_args_list")
load("@rules_cc//cc/toolchains:feature.bzl", "cc_feature")
load("@rules_cc//cc/toolchains:feature_constraint.bzl", "cc_feature_constraint")
load("@rules_cc//cc/toolchains:toolchain.bzl", "cc_toolchain")
load("@rules_cc//cc/toolchains:tool_map.bzl", "cc_tool_map")
load("//rules:actions.bzl", "OT_ACTION_LLVM_PROFDATA", "OT_ACTION_OBJDUMP")

package(default_visibility = ["//visibility:public"])

platform(
    name = "pavona_platform",
    constraint_values = [
        "@platforms//cpu:riscv32",
        "@platforms//os:none",
        ":device",
    ],
)

constraint_setting(name = "target")

constraint_value(
    name = "host",
    constraint_setting = "target",
)

constraint_value(
    name = "device",
    constraint_setting = "target",
)

config_setting(
    name = "on_device_config",
    constraint_values = [":device"],
)

toolchain(
    name = "cc_toolchain_opentitan",
    target_compatible_with = [
        "@platforms//cpu:riscv32",
        "@platforms//os:none",
    ],
    toolchain = ":pavona_toolchain",
    toolchain_type = "@bazel_tools//tools/cpp:toolchain_type",
)

# Collects a set of tools, arguments, and features into a C/C++ toolchain.
cc_toolchain(
    name = "pavona_toolchain",
    args = [
        ":system_includes",
        ":arch_rv32imc",
        ":arch_rv32imcb",
        ":abi",
        ":warnings",
        ":reproducible",
        ":symbol_garbage_collection",
        ":constructor_destructor",
        ":nostdinc",
        ":discard_locals",
    ],
    enabled_features = [
        "@rules_cc//cc/toolchains/args:experimental_replace_legacy_action_config_features",
        ":feat_rv32_bitmanip",
        ":feat_warnings_as_errors",
        ":feat_use_lld",
        ":feat_lto",
        ":feat_minsize",
    ],
    known_features = [
        ":feat_cryptolib_base_warnings",
        ":feat_cryptolib_warnings",
        "@rules_cc//cc/toolchains/args:experimental_replace_legacy_action_config_features",
        ":feat_warnings_as_errors",
        ":feat_coverage",
        ":feat_use_lld",
        ":feat_lto",
        ":feat_minsize",
        ":feat_dbg",
        ":feat_fastbuild",
        ":feat_opt",
        ":feat_rv32_bitmanip",
    ],
    tool_map = ":tool_map",
)

# Map from C/C++ compilation actions to tools.
cc_tool_map(
    name = "tool_map",
    tools = {
        "@rules_cc//cc/toolchains/actions:ar_actions": "@llvm_toolchain_llvm//:bin/llvm-ar",
        "@rules_cc//cc/toolchains/actions:assembly_actions": "@llvm_toolchain_llvm//:bin/clang",
        "@rules_cc//cc/toolchains/actions:c_compile": "@llvm_toolchain_llvm//:bin/clang",
        "@rules_cc//cc/toolchains/actions:cpp_compile_actions": "@llvm_toolchain_llvm//:bin/clang++",
        "@rules_cc//cc/toolchains/actions:link_actions": "@llvm_toolchain_llvm//:bin/clang",
        "@rules_cc//cc/toolchains/actions:llvm_cov": "@llvm_toolchain_llvm//:bin/llvm-cov",
        "@rules_cc//cc/toolchains/actions:objcopy_embed_data": "@llvm_toolchain_llvm//:bin/llvm-objcopy",
        "@rules_cc//cc/toolchains/actions:strip": "@llvm_toolchain_llvm//:bin/llvm-strip",
        ":action_llvm_profdata": "@llvm_toolchain_llvm//:bin/llvm-profdata",
        ":action_objdump": "@llvm_toolchain_llvm//:bin/llvm-objdump",
    },
)

cc_action_type(
    name = "action_llvm_profdata",
    action_name = OT_ACTION_LLVM_PROFDATA,
)

cc_action_type(
    name = "action_objdump",
    action_name = OT_ACTION_OBJDUMP,
)

# minsize feature to switch between Os and Oz.
cc_feature(
    name = "feat_minsize",
    feature_name = "minsize",
)

cc_feature_constraint(
    name = "constraint_minsize",
    all_of = [":feat_minsize"],
)

cc_feature_constraint(
    name = "constraint_no_minsize",
    none_of = [":feat_minsize"],
)

cc_feature_constraint(
    name = "constraint_minsize_lld",
    all_of = [
        ":feat_minsize",
        ":feat_use_lld",
    ],
)

# Built-in Bazel feature enabled for optimized builds.
cc_feature(
    name = "feat_opt",
    args = [
        ":optsize",
        ":minsize",
        ":minsize_inline_cc",
        ":minsize_inline_ld",
        ":default_debug_info",
        ":lto",
    ],
    overrides = "@rules_cc//cc/toolchains/features:opt",
)

cc_args(
    name = "default_debug_info",
    actions = ["@rules_cc//cc/toolchains/actions:compile_actions"],
    args = [
        "-g",
        "-gdwarf-4",
    ],
)

cc_args(
    name = "optsize",
    actions = ["@rules_cc//cc/toolchains/actions:compile_actions"],
    args = [
        "-Os",
    ],
    requires_any_of = [":constraint_no_minsize"],
)

cc_args(
    name = "minsize",
    actions = ["@rules_cc//cc/toolchains/actions:compile_actions"],
    args = [
        "-Oz",
    ],
    requires_any_of = [":constraint_minsize"],
)

# Inline slightly more which is actually smaller.
cc_args(
    name = "minsize_inline_cc",
    actions = ["@rules_cc//cc/toolchains/actions:compile_actions"],
    args = [
        "-mllvm",
        "--inline-threshold=10",
    ],
    requires_any_of = [":constraint_minsize_lld"],
)

cc_args(
    name = "minsize_inline_ld",
    actions = ["@rules_cc//cc/toolchains/actions:link_actions"],
    args = [
        "-Wl,-mllvm",
        "-Wl,--inline-threshold=10",
    ],
    requires_any_of = [":constraint_minsize_lld"],
)

# Built-in Bazel feature enabled for debug builds.
cc_feature(
    name = "feat_dbg",
    args = [":dbg"],
    overrides = "@rules_cc//cc/toolchains/features:dbg",
)

cc_args(
    name = "dbg",
    actions = ["@rules_cc//cc/toolchains/actions:compile_actions"],
    args = [
        "-O0",
        "-g3",
    ],
)

# Built-in Bazel feature for fast builds.
cc_feature(
    name = "feat_fastbuild",
    args = [
        ":optsize",
        ":minsize",
        ":minsize_inline_cc",
        ":minsize_inline_ld",
        ":default_debug_info",
    ],
    overrides = "@rules_cc//cc/toolchains/features:fastbuild",
)

cc_args(
    name = "nostdinc",
    actions = ["@rules_cc//cc/toolchains/actions:compile_actions"],
    args = ["-nostdinc"],
)

copy_directory(
    name = "lib-clang-include",
    src = "@llvm_toolchain_llvm//:lib/clang/23/include",
    out = "toolchain",
)

cc_args(
    name = "system_includes",
    actions = ["@rules_cc//cc/toolchains/actions:compile_actions"],
    args = [
        "-isystem",
        "{clang-include}",
        "-isystem",
        "{freestanding}",
    ],
    data = [
        ":lib-clang-include",
        "//sw/device/lib/base/freestanding",
    ],
    format = {
        "clang-include": ":lib-clang-include",
        "freestanding": "//sw/device/lib/base/freestanding",
    },
)

# This feature can be disabled to remove the bitmanip extensions.
cc_feature(
    name = "feat_rv32_bitmanip",
    feature_name = "rv32_bitmanip",
)

cc_feature_constraint(
    name = "constraint_bitmanip",
    all_of = [":feat_rv32_bitmanip"],
)

cc_feature_constraint(
    name = "constraint_no_bitmanip",
    none_of = [":feat_rv32_bitmanip"],
)

cc_args(
    name = "arch_rv32imcb",
    actions = [
        "@rules_cc//cc/toolchains/actions:compile_actions",
        "@rules_cc//cc/toolchains/actions:link_actions",
    ],
    args = [
        "--target=riscv32-unknown-elf",
        "-march=rv32imc_zba_zbb_zbc_zbs",
    ],
    requires_any_of = [":constraint_bitmanip"],
)

cc_args(
    name = "arch_rv32imc",
    actions = [
        "@rules_cc//cc/toolchains/actions:compile_actions",
        "@rules_cc//cc/toolchains/actions:link_actions",
    ],
    args = [
        "--target=riscv32-unknown-elf",
        "-march=rv32imc",
    ],
    requires_any_of = [":constraint_no_bitmanip"],
)

cc_args(
    name = "abi",
    actions = [
        "@rules_cc//cc/toolchains/actions:compile_actions",
        "@rules_cc//cc/toolchains/actions:link_actions",
    ],
    args = [
        "-mabi=ilp32",
        "-mcmodel=medium",
        "-mlittle-endian",
    ],
)

# NOTE: please keep this list of warnings in sync with the warnings in
# `compile_flags.txt` so that `clangd` can see them.
cc_args(
    name = "warnings",
    actions = ["@rules_cc//cc/toolchains/actions:compile_actions"],
    args = [
        "-Wall",
        "-Walloca",
        "-Warray-bounds-pointer-arithmetic",
        "-Wcast-function-type-strict",
        "-Wcomma",
        "-Wconversion",
        "-Wdouble-promotion",
        "-Wduplicate-enum",
        "-Wextra",
        "-Wflexible-array-extensions",
        "-Wfloat-equal",
        "-Wformat=2",
        "-Wgnu",
        "-Wimplicit-fallthrough",
        "-Wincompatible-function-pointer-types-strict",
        "-Winvalid-pch",
        "-Wloop-analysis",
        "-Wnested-anon-types",
        "-Wno-covered-switch-default",
        "-Wno-error=unused-function",
        "-Wno-gnu-auto-type",
        "-Wno-gnu-empty-initializer",
        "-Wno-gnu-statement-expression-from-macro-expansion",
        "-Wno-gnu-zero-variadic-macro-arguments",
        "-Wno-sign-compare",
        "-Wno-unused-parameter",
        "-Wno-zero-length-array",
        "-Wnull-dereference",
        "-Wpointer-arith",
        "-Wshift-sign-overflow",
        "-Wsigned-enum-bitfield",
        "-Wstrict-prototypes",
        "-Wswitch-default",
        "-Wtype-limits",
        "-Wunaligned-access",
    ],
)

# Feature which turns all warnings into fatal errors.
cc_feature(
    name = "feat_warnings_as_errors",
    args = [":warnings_as_errors"],
    feature_name = "warnings_as_errors",
)

cc_args(
    name = "warnings_as_errors",
    actions = ["@rules_cc//cc/toolchains/actions:compile_actions"],
    args = ["-Werror"],
)

cc_args(
    name = "reproducible",
    actions = ["@rules_cc//cc/toolchains/actions:compile_actions"],
    args = ["-Werror=date-time"],
)

cc_feature(
    name = "feat_coverage",
    args = [
        ":coverage_indicator_cc",
        ":coverage_indicator_ld",
        ":coverage_profile",
        ":coverage_single_byte",
        ":sha1_build_id",
    ],
    overrides = "@rules_cc//cc/toolchains/features/legacy:coverage",
)

cc_args(
    name = "coverage_single_byte",
    actions = ["@rules_cc//cc/toolchains/actions:compile_actions"],
    args = [
        "-mllvm",
        "--enable-single-byte-coverage",
    ],
)

cc_args(
    name = "coverage_profile",
    actions = [
        "@rules_cc//cc/toolchains/actions:compile_actions",
        "@rules_cc//cc/toolchains/actions:link_actions",
    ],
    args = [
        "-fprofile-instr-generate",
        "-fcoverage-mapping",
    ],
)

cc_args(
    name = "coverage_indicator_cc",
    actions = ["@rules_cc//cc/toolchains/actions:compile_actions"],
    args = ["-DOT_COVERAGE_INSTRUMENTED=1"],
)

cc_args(
    name = "coverage_indicator_ld",
    actions = ["@rules_cc//cc/toolchains/actions:link_actions"],
    args = ["-Wl,--defsym=_ot_coverage_instrumented=1"],
)

cc_args(
    name = "sha1_build_id",
    actions = ["@rules_cc//cc/toolchains/actions:link_actions"],
    args = ["-Wl,--build-id=sha1"],
)

cc_feature(
    name = "feat_use_lld",
    args = [":use_lld"],
    feature_name = "use_lld",
)

cc_args(
    name = "use_lld",
    actions = ["@rules_cc//cc/toolchains/actions:link_actions"],
    args = ["-fuse-ld=lld"],
)

cc_feature(
    name = "feat_lto",
    args = [":lto"],
    feature_name = "lto",
)

cc_args(
    name = "lto",
    actions = [
        "@rules_cc//cc/toolchains/actions:compile_actions",
        "@rules_cc//cc/toolchains/actions:link_actions",
    ],
    args = ["-flto"],
)

cc_args(
    name = "unique_sections",
    actions = ["@rules_cc//cc/toolchains/actions:compile_actions"],
    args = [
        "-ffunction-sections",
        "-fdata-sections",
    ],
)

cc_args(
    name = "gc_sections",
    actions = ["@rules_cc//cc/toolchains/actions:link_actions"],
    args = ["-Wl,--gc-sections"],
)

cc_args_list(
    name = "symbol_garbage_collection",
    args = [
        ":unique_sections",
        ":gc_sections",
    ],
)

cc_args(
    name = "constructor_destructor",
    actions = ["@rules_cc//cc/toolchains/actions:compile_actions"],
    args = [
        # Indicate that this program may not necessarily be able to use standard system calls.
        "-ffreestanding",
        # Instantiate global variables only once.
        "-fno-common",
    ],
)

# Strip local `.L` symbols at link time:
cc_args(
    name = "discard_locals",
    actions = ["@rules_cc//cc/toolchains/actions:link_actions"],
    args = ["-Wl,--discard-locals"],
)

filegroup(
    name = "doc_files",
    srcs = ["README.md"],
)

# All cryptolib warnings.
cc_feature(
    name = "feat_cryptolib_warnings",
    args = [
        ":cryptolib_base_warnings_args",
        ":cryptolib_warnings_args",
    ],
    feature_name = "cryptolib_warnings",
)

# Base cryptolib warnings, for code that does not build with all yet.
# This is the same as feat_cryptolib_warnings but with additional exclusions.
cc_feature(
    name = "feat_cryptolib_base_warnings",
    args = [
        ":cryptolib_base_warnings_args",
        ":cryptolib_warnings_args",
        ":cryptolib_warning_exclusions_args",
    ],
    feature_name = "cryptolib_base_warnings",
)

# Host variant of cryptolib_warnings with only the base warnings.
cc_feature(
    name = "feat_cryptolib_warnings_host",
    args = [":cryptolib_base_warnings_args"],
    feature_name = "cryptolib_warnings",
)

cc_args(
    name = "cryptolib_base_warnings_args",
    actions = ["@rules_cc//cc/toolchains/actions:compile_actions"],
    args = [
        "-Wunreachable-code",
        "-Wunused-parameter",
    ],
)

cc_args(
    name = "cryptolib_warnings_args",
    actions = ["@rules_cc//cc/toolchains/actions:compile_actions"],
    args = [
        "-Wassign-enum",
        "-Wconditional-uninitialized",
        "-Wmissing-prototypes",
        "-Wshadow-all",
        "-Wsign-compare",
        "-Wsizeof-array-div",
        "-Wsizeof-pointer-div",
        "-Wstatic-in-inline",
        "-Wtautological-constant-in-range-compare",
        "-Wtype-limits",
        "-Wundef",
        "-Wunreachable-code-aggressive",
        "-Wno-unreachable-code-break",
        "-Wwrite-strings",
        "-Wvla",
        "-Wzero-as-null-pointer-constant",
    ],
)

cc_args(
    name = "cryptolib_warning_exclusions_args",
    actions = ["@rules_cc//cc/toolchains/actions:compile_actions"],
    args = [
        "-Wno-missing-prototypes",
        "-Wno-vla",
    ],
)
