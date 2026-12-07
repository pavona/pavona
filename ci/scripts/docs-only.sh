#!/usr/bin/env bash
# Copyright zeroRISC Inc.
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0

usage () {
  echo "usage: $0 [files ...]"
  echo "    Check from a set of files whether or not the changes are purely"
  echo "    documentation changes. Useful for deciding whether or not to re-run"
  echo "    a test."
}

if [ "$#" = 0 ]; then
  usage
  exit 0
fi

for f in "$@"; do
  if ! [ -e "$f" ]; then
    echo "ERROR: $f does not exist"
    echo ""
    usage
    exit 1
  fi

  # if any non-documentation files found, then changes are not doc-only
  # doc files includes the actual docs plus images and styling
  if [ -z "$(echo $f | grep -E '.*\.(md|html|rst|svg|png|drawio|excalidraw|css)$')" ]; then
    echo false
    exit 0
  fi
done

echo true
exit 0
