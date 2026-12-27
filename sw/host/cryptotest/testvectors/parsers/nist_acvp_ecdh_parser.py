#!/usr/bin/env python3
# Copyright zeroRISC Inc.
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0

"""Parser for converting ACVP KAS-ECC-SSC prompts to JSON.

Supports P-256 and P-384.
"""

import argparse
import json
import sys

import jsonschema

from acvp_util import acvp_common, load_vector_set

# Mapping from the curve names used by NIST to those used by cryptotest
CURVES = {
    "P-256": "p256",
    "P-384": "p384",
}


def apply_expected(test_vectors, path):
    """Folds an expectedResults.json onto the test cases, the way the
    Wycheproof vectors carry theirs. A prompt with no answers is answered
    without checking, which is the production case."""
    if path is None:
        return
    expected = load_vector_set(path)
    answers = {test["tcId"]: test
               for group in expected["testGroups"]
               for test in group["tests"]}
    for vector in test_vectors:
        answer = answers.get(vector["test_case_id"], {})
        if "z" in answer:
            vector["z"] = list(bytes.fromhex(answer["z"]))
            vector["result"] = True
        elif "testPassed" in answer:
            vector["result"] = answer["testPassed"]


def parse_ecdh(data):
    """Parse an ECDH prompt or internalProjection."""
    test_vectors = []
    for group in data["testGroups"]:
        if group["domainParameterGenerationMode"] not in CURVES:
            raise SystemExit(f"parse_ecdh: curves outside {list(CURVES.keys())} are not "
                             "implemented")
        if "hashFunctionZ" in group:
            raise SystemExit("parse_ecdh: hashing of the shared secret is not implemented")
        if group["scheme"] != "ephemeralUnified":
            raise SystemExit("parse_ecdh: schemes other than ephemeralUnified are not implemented")
        curve = CURVES[group["domainParameterGenerationMode"]]
        for test in group["tests"]:
            qx = bytes.fromhex(test["ephemeralPublicServerX"])
            qy = bytes.fromhex(test["ephemeralPublicServerY"])
            vector = {
                **acvp_common(data, group),
                "test_case_id": test["tcId"],
                "operation": ("derive" if group["testType"] == "VAL"
                              else "keygen_derive"),
                "curve": curve,
                "qx": list(qx),
                "qy": list(qy),
            }
            if group["testType"] == "AFT":
                vector["result"] = True
            if group["testType"] == "VAL":
                vector["d"] = list(bytes.fromhex(test["ephemeralPrivateIut"]))
                vector["z"] = list(bytes.fromhex(test["z"]))
            test_vectors.append(vector)
    return test_vectors


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Parsing utility for ACVP ECDH prompts.")
    parser.add_argument(
        "--src",
        type=str,
        help="Source ACVP test vector file.",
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
        choices=["ecdh"],
        required=True,
        help="Type of test vectors to parse.",
    )
    args = parser.parse_args()

    test_vectors = parse_ecdh(load_vector_set(args.src))
    apply_expected(test_vectors, args.expected)

    with open(args.schema) as schema_file:
        schema = json.load(schema_file)
    jsonschema.validate(test_vectors, schema)

    with open(args.dst, "w") as dst:
        json.dump(test_vectors, dst, indent=4)

    return 0


if __name__ == "__main__":
    sys.exit(main())
