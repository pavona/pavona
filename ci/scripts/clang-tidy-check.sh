#!/usr/bin/env bash
# Copyright zeroRISC Inc.
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0

# Run clang-tidy over the device software for each specified top.
# Once for the host and once for riscv.

set -eo pipefail

if [ $# -eq 0 ]; then
  echo "Usage: $0 topname"
  exit 1
fi

clangtidy=(--aspects=rules/quality.bzl%clang_tidy_ci_aspect --output_groups=clang_tidy --keep_going)

all=//sw/device/...

# penetrationtests is excluded because it is not lint-clean yet.
excluded="
    except //sw/device/tests/penetrationtests/...
    except attr(tags, 'manual', $all)"

host_query="
    $all
    $excluded
    except kind('pavona_binary|pavona_test', $all)"

device_query="
    $all
    $excluded
    except kind('cc_binary|py_', $all)
    except attr(name, '_on_host_do_not_use_directly\$', $all)"

targets="$(mktemp)"
trap 'rm -f "$targets"' EXIT

rc=0
for top in "$@"; do
  echo "clang-tidy for $top: host"
  ./bazelisk.sh query "$host_query" >"$targets"
  ./bazelisk.sh build "${clangtidy[@]}" \
    --//hw/top="$top" --skip_incompatible_explicit_targets \
    --target_pattern_file="$targets" || rc=1

  echo "clang-tidy for $top: riscv32"
  ./bazelisk.sh query "$device_query" >"$targets"
  ./bazelisk.sh build "${clangtidy[@]}" --config=riscv32 \
    --//hw/top="$top" --skip_incompatible_explicit_targets \
    --target_pattern_file="$targets" || rc=1
done

exit $rc
