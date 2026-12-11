#!/usr/bin/env python3
# Copyright zeroRISC Inc.
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0
r"""Lint Hjson files (using `basegen.lib.import_hjson`)
"""
from pathlib import Path
import hjson
from basegen.lib import REPO_TOP, import_hjson

import argparse
import sys


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--files",
                        type=Path,
                        nargs="+",
                        default=None,
                        help="Hjson files to lint; defaults to all in repo")
    parser.add_argument("--verbose", "-v",
                        action="store_true")
    args = parser.parse_args()

    if not args.files:
        files = REPO_TOP.rglob("*.hjson")
    else:
        files = set()
        for f in args.files:
            if f.is_file():
                files.add(f)
            elif f.is_dir():
                files.update(f.rglob("*.hjson"))
            else:
                raise FileNotFoundError(f)

    bad_hjsons = set()
    for hjson_file in files:
        try:
            import_hjson(hjson_file)
            if args.verbose:
                print(f"{hjson_file} is good")
        except hjson.HjsonDecodeError as e:
            print(e.msg)  # don't error out
            bad_hjsons.add(hjson_file)

    sys.exit(1 if bad_hjsons else 0)
