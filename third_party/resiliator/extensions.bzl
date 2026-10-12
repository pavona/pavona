# Copyright Konrad Jansen, Vincent Quentin Ulitzsch, Niclas Kuehnapfel
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0

load("@bazel_tools//tools/build_defs/repo:http.bzl", "http_archive")

resiliator = module_extension(
    implementation = lambda _: _resiliator_repos(),
)

def _resiliator_repos():
    # Pin the Verilator fork providing --resiliator.
    RESILIATOR_VERILATOR_COMMIT = "8e619badc37fc03e2423409553c6b302025b7be0"
    http_archive(
        name = "verilator_resiliator",
        urls = [
            "https://github.com/viniul/resiliator-verilator/archive/{}.tar.gz".format(RESILIATOR_VERILATOR_COMMIT),
        ],
        strip_prefix = "resiliator-verilator-" + RESILIATOR_VERILATOR_COMMIT,
        build_file = "@pavona_pavona//third_party/resiliator:BUILD.resiliator.bazel",
        sha256 = "00474256e17d31377a89d2c298a8de6de5e4e87d9c8b31b3f6e67abb4a80d25a",
    )
