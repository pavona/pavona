#!/usr/bin/env python3
# Copyright Konrad Jansen, Vincent Quentin Ulitzsch, Niclas Kuehnapfel
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0

import argparse
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys
import tempfile


ROOT_DIR = Path(__file__).resolve().parents[2]
DEFAULT_CONFIG = ROOT_DIR / "hw/top_egret/dv/resiliator/config.json"


def load_config(path):
    with path.open(encoding="utf-8") as config_file:
        return json.load(config_file)


def run(command, **kwargs):
    print(f"+ {shlex.join(str(arg) for arg in command)}", flush=True)
    subprocess.run([str(arg) for arg in command], check=True, **kwargs)


def bazel_output(bazel, extra_flags, target):
    command = [bazel, "cquery", *extra_flags, "--output=files", target]
    result = subprocess.run(command, check=True, cwd=ROOT_DIR, stdout=subprocess.PIPE, text=True)
    output = result.stdout.strip()
    if not output:
        raise RuntimeError(f"Bazel returned no files for {target}")
    path = Path(output)
    if not path.is_absolute():
        path = ROOT_DIR / path
    return path.resolve(strict=True)


def write_github_output(name, value):
    output_file = os.environ.get("GITHUB_OUTPUT")
    if output_file:
        with open(output_file, "a", encoding="utf-8") as output:
            output.write(f"{name}={value}\n")


def main():
    parser = argparse.ArgumentParser(description="Run a Resiliator fault-injection campaign")
    parser.add_argument("top", nargs="?", help="top-level design (defaults to the config value)")
    parser.add_argument("--config", type=Path, default=DEFAULT_CONFIG)
    args = parser.parse_args()

    config = load_config(args.config)
    top = args.top or config["top"]
    if top != config["top"]:
        raise RuntimeError(f"Config supports top '{config['top']}', not '{top}'")

    bazel = ROOT_DIR / "bazelisk.sh"
    extra_flags = [f"--//hw/top={top}", *shlex.split(os.environ.get("BAZEL_EXTRA_FLAGS", ""))]
    build = config["build"]
    simulation = config["simulation"]

    print("::group::Build Resiliator model and firmware")
    try:
        run(
            [
                bazel,
                "build",
                f"--//hw:make_options=-j,{build['jobs']}",
                *extra_flags,
                *build["targets"],
            ],
            cwd=ROOT_DIR,
        )
    finally:
        print("::endgroup::")

    simulator = bazel_output(bazel, extra_flags, simulation["simulator_target"])
    firmware = bazel_output(bazel, extra_flags, simulation["firmware_target"])

    work_dir = Path(tempfile.mkdtemp())
    output_dir = work_dir / simulation["output_directory"]
    print(f"Campaign results: {output_dir}")
    write_github_output("results", output_dir)

    command = [
        simulator,
        f"+firmware={firmware}",
        f"+timeout={simulation['timeout']}",
    ]
    window = os.environ.get("RESILIATOR_WINDOW")
    if window:
        command.extend(["-w", window])

    print("::group::Resiliator Fault injection campaign")
    try:
        run(command, cwd=work_dir, stdin=subprocess.DEVNULL)
    finally:
        print("::endgroup::")

    results_file = output_dir / simulation["results_file"]
    if not results_file.is_file():
        raise RuntimeError("Campaign produced no sim_results file")

    results = results_file.read_text(encoding="utf-8")
    if re.search(r"^Total Flip-Flops\s*:\s*0\s*$", results, re.MULTILINE):
        raise RuntimeError(
            "No flip-flops were targeted. Check the --resiliator prefix in ibex_resiliator.core"
        )

    total_results = re.search(r"^Total Results\s*:\s*(\d+)\s*$", results, re.MULTILINE)
    if not total_results or int(total_results.group(1)) == 0:
        raise RuntimeError("Campaign produced no injection results. Check RESILIATOR_WINDOW.")

    # The complete per-flop table remains in the uploaded results artifact.
    summary = results.split("\nPer flip-flop:", 1)[0]
    print(summary, end="" if summary.endswith("\n") else "\n")

    findings = sum(line.startswith("Successful injection") for line in results.splitlines())
    if findings:
        label = "finding" if findings == 1 else "findings"
        print(f"{top}: FAIL ({findings} {label})")
        return 1
    print(f"{top}: PASS (0 findings)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
