#!/usr/bin/env bash
# Copyright zeroRISC Inc.
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0

# Script that writes a platform-customized `.bazelrc` file that enables
# read-only use of the Bazel remote cache for the current platform.

set -eou pipefail

CACHE_RCFILE="$(dirname $0)/../../../.remote-cache.bazelrc"
source /etc/os-release
cat > ${CACHE_RCFILE} <<__END__
common --remote_cache=https://storage.googleapis.com/pavona-bazel-cache
build --remote_default_exec_properties=OSVersion="${NAME}_${VERSION_ID}"
build --remote_upload_local_results=false
__END__
