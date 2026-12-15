# Copyright lowRISC contributors (OpenTitan project).
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0

load("@rules_cc//cc:cc_library.bzl", "cc_library")
load("@rules_python//python:defs.bzl", "py_library")
load("//rules/pavona:util.bzl", "flatten")
load(
    "//rules:autogen.bzl",
    "pavona_ip_dt",
    "pavona_top_dt_api",
)
load(
    "//hw/top:defs.bzl",
    "ALL_IP_NAMES",
    "pavona_if_ip",
    "pavona_require_ip",
    "pavona_select_ip_attr",
)

package(default_visibility = ["//visibility:public"])

# DT binding extensions.

py_library(
    name = "clkmgr_ipconfig",
    srcs = ["clkmgr_ipconfig.py"],
    deps = [
        "//util/ipgen",
    ],
)

py_library(
    name = "clkmgr_binding",
    srcs = ["clkmgr_binding.py"],
    deps = [
        ":clkmgr_ipconfig",
        "//util/dtgen:helper",
        "//util/topgen",
    ],
)

py_library(
    name = "rstmgr_ipconfig",
    srcs = ["rstmgr_ipconfig.py"],
    deps = [
        "//util/ipgen",
    ],
)

py_library(
    name = "rstmgr_binding",
    srcs = ["rstmgr_binding.py"],
    deps = [
        ":rstmgr_ipconfig",
        "//util/dtgen:helper",
        "//util/topgen",
    ],
)

py_library(
    name = "pwrmgr_ipconfig",
    srcs = ["rstmgr_ipconfig.py"],
    deps = [
        "//util/ipgen",
    ],
)

py_library(
    name = "pwrmgr_binding",
    srcs = ["pwrmgr_binding.py"],
    deps = [
        ":pwrmgr_ipconfig",
        "//util/dtgen:helper",
        "//util/topgen",
    ],
)

# DT.

pavona_top_dt_api(
    name = "api",
    deps = ["//hw/top:top_lib"],
)

[
    pavona_ip_dt(
        name = "{}".format(ip),
        ip = ip,
        target_compatible_with = pavona_require_ip(ip),
    )
    for ip in ALL_IP_NAMES
]

cc_library(
    name = "headers",
    hdrs = flatten([
        pavona_if_ip(
            ip,
            ["{}_hdr".format(ip)],
            [],
        )
        for ip in ALL_IP_NAMES
    ]),
    deps = [":api"] + flatten([
        pavona_select_ip_attr(
            ip,
            "dt_hdr_deps",
            default = [],
            required = False,
        )
        for ip in ALL_IP_NAMES
    ]),
)

[
    cc_library(
        name = "{}".format(ip),
        srcs = [":{}_src".format(ip)],
        deps = [":headers"] + pavona_select_ip_attr(
            ip,
            "dt_src_deps",
            default = [],
            required = False,
        ),
    )
    for ip in ALL_IP_NAMES
]

cc_library(
    name = "dt",
    srcs = [],
    deps = flatten([
        pavona_if_ip(
            ip,
            ["{}".format(ip)],
            [],
        )
        for ip in ALL_IP_NAMES
    ]),
)
