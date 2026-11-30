#!/usr/bin/env python3
# Copyright zeroRISC Inc.
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0

"""Parser for converting ACVP EdDSA prompts to JSON.

Reads a `prompt.json` vector set: the inputs an ACVP session hands the
implementation under test. The harness assembles the response.
Supports:
  - EDDSA-sigVer-1.0 (sigver)

Each test carries the `tg_id` and `vs_id` it came from, which the harness
needs to rebuild the test group structure of the response.

Pure Ed25519 and HashEd25519 are supported. Ed448 is not.
"""

import argparse
import json
import sys

import jsonschema

from acvp_util import acvp_common, apply_expected, load_vector_set


def parse_sigver(data):
    """Parse an EDDSA-sigVer prompt. Response: testPassed."""
    test_vectors = []
    for group in data["testGroups"]:
        if group["curve"] != "ED-25519":
            raise SystemExit("parse_sigver: curves other than ED-25519 are not implemented")
        mode = "hash_eddsa" if group["preHash"] else "eddsa"
        for test in group["tests"]:
            test_vectors.append({
                **acvp_common(data, group),
                "test_case_id": test["tcId"],
                "operation": "verify",
                "sign_mode": mode,
                "message": list(bytes.fromhex(test["message"])),
                "public_key": list(bytes.fromhex(test["q"])),
                "signature": list(bytes.fromhex(test["signature"])),
            })
    return test_vectors


def parse_siggen(data):
    """Parse EDDSA-SigGen internalProjection.

    Supports both pure Ed25519 (preHash=false) and HashEd25519
    (preHash=true).
    """
    test_vectors = []
    for group in data["testGroups"]:
        if group["curve"] != "ED-25519":
            continue

        pre_hash = group.get("preHash", False)
        d = list(bytes.fromhex(group["d"]))
        q = list(bytes.fromhex(group["q"]))
        for test in group["tests"]:
            msg_bytes = bytes.fromhex(test["message"])
            context = list(bytes.fromhex(test.get("context", "")))
            message = list(msg_bytes)
            sign_mode = "hash_eddsa" if pre_hash else "eddsa"
            test_vectors.append({
                "vendor": "acvp",
                "test_case_id": test["tcId"],
                "algorithm": "EDDSA",
                "operation": "sign",
                "sign_mode": sign_mode,
                "private_key": d,
                "public_key": q,
                "message": message,
                "context": context,
                "expected_signature": list(bytes.fromhex(test["signature"])),
                "result": True,
            })
    return test_vectors


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Parsing utility for ACVP EdDSA prompts.")
    parser.add_argument(
        "--src",
        type=str,
        help="Source ACVP prompt file.",
    )
    parser.add_argument(
        "--dst",
        type=str,
        help="Destination output JSON file.",
    )
    parser.add_argument(
        "--expected",
        type=str,
        help="ACVP expectedResults.json holding the answers to the prompt. "
        "Without it the test vectors carry no expected outputs and the "
        "harness only records what the device returns.",
    )
    parser.add_argument(
        "--schema",
        type=str,
        help="JSON schema file for validation.",
    )
    parser.add_argument(
        "--test-type",
        choices=["siggen", "sigver"],
        required=True,
        help="Type of test vectors to parse.",
    )
    args = parser.parse_args()

    raw_data = load_vector_set(args.src)

    if args.test_type == "siggen":
        test_vectors = parse_siggen(raw_data)
    elif args.test_type == "sigver":
        test_vectors = parse_sigver(raw_data)

    apply_expected(test_vectors, args.expected)

    with open(args.schema) as schema_file:
        schema = json.load(schema_file)
    jsonschema.validate(test_vectors, schema)

    with open(args.dst, "w") as dst:
        json.dump(test_vectors, dst, indent=4)

    return 0


if __name__ == "__main__":
    sys.exit(main())
