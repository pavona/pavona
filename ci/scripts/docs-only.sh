#!/usr/bin/env bash
# Copyright zeroRISC Inc.
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0

usage () {
  echo "usage: $0 [--base-ref=<base_ref>] [files ...]"
  echo "    Check from a set of files whether or not the changes are purely"
  echo "    documentation changes. Useful for deciding whether or not to re-run"
  echo "    a test."
}

if [[ "$1" == --base-ref=* ]]; then
  BASE_REF="${1:11}"
  shift
else
  BASE_REF=
fi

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
  # Hjson configs may or may not only alter docs, further investigation needed
  if [ -z "$(echo $f | grep -E '.*\.(md|html|rst|svg|png|drawio|excalidraw|css|hjson)$')" ]; then
    echo false
    exit 0
  fi

  # compare before and after Hjson values to see if only docs affected
  # ignore doc-only fields of descriptions and feature lists
  if [ -n "$(echo $f | grep -E '.*\.hjson$')" ]; then
    if [ -n "$(echo $f | grep '_testplan.hjson')" ]; then continue; fi
    if [ -z "$BASE_REF" ]; then
      echo "ERROR: need base git ref to determine if Hjson changes are doc-only ($f)"
      exit 1
    fi

    hjson -c "$f" | jq -S 'walk(if type == "object" then del(.desc, .features) else . end)' > current.json

    # make sure to preserve current version of Hjson even after checkout of previous version
    cp "$f" "$f".current
    git checkout --quiet "$BASE_REF" -- "$f" &> /dev/null

    # if file is new, then changes are not only docs
    if [ "$?" -ne 0 ]; then
      rm current.json "$f".current
      echo false
      exit 0
    fi

    hjson -c "$f" | jq -S 'walk(if type == "object" then del(.desc, .features) else . end)' > old.json
    mv -f "$f".current "$f"

    if [ -n "$(diff -q old.json current.json)" ]; then
      rm old.json current.json
      echo false
      exit 0
    fi
    rm old.json current.json
  fi
done

echo true
exit 0
