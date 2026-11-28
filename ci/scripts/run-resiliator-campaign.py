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


def run_campaign(simulator, firmware, simulation, work_dir):
    work_dir.mkdir()
    output_dir = work_dir / simulation["output_directory"]
    print(f"Campaign results: {output_dir}")

    command = [
        simulator,
        f"+firmware={firmware}",
        f"+timeout={simulation['timeout']}",
    ]
    window = os.environ.get("RESILIATOR_WINDOW")
    if window:
        command.extend(["-w", window])

    run(command, cwd=work_dir, stdin=subprocess.DEVNULL)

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

    return sum(line.startswith("Successful injection") for line in results.splitlines())


def main():
    parser = argparse.ArgumentParser(description="Run Resiliator fault-injection campaigns")
    parser.add_argument("top", nargs="?", help="top-level design (defaults to the config value)")
    parser.add_argument("--config", type=Path, default=DEFAULT_CONFIG)
    parser.add_argument(
        "--campaign", choices=("icache", "no_icache"), help="run one campaign (defaults to both)"
    )
    args = parser.parse_args()

    config = load_config(args.config)
    top = args.top or config["top"]
    if top != config["top"]:
        raise RuntimeError(f"Config supports top '{config['top']}', not '{top}'")

    bazel = ROOT_DIR / "bazelisk.sh"
    extra_flags = [f"--//hw/top={top}", *shlex.split(os.environ.get("BAZEL_EXTRA_FLAGS", ""))]
    build = config["build"]
    simulation = config["simulation"]
    campaigns = simulation["campaigns"]
    if args.campaign:
        campaigns = {args.campaign: campaigns[args.campaign]}

    print("::group::Build Resiliator model and firmware")
    try:
        run(
            [
                bazel,
                "build",
                f"--//hw:make_options=-j,{build['jobs']}",
                *extra_flags,
                *build["targets"],
                *campaigns.values(),
            ],
            cwd=ROOT_DIR,
        )
    finally:
        print("::endgroup::")

    simulator = bazel_output(bazel, extra_flags, simulation["simulator_target"])
    work_dir = Path(tempfile.mkdtemp())
    write_github_output("results", work_dir)

    # Successful injections fail the CI after all campaigns are done.
    # Exceptions fail the CI immediately.
    exit_code = 0
    for name, target in campaigns.items():
        print(f"::group::Resiliator campaign: {name}")
        try:
            firmware = bazel_output(bazel, extra_flags, target)
            findings = run_campaign(simulator, firmware, simulation, work_dir / name)
        finally:
            print("::endgroup::")

        if findings > 0:
            exit_code = 1
            label = "finding" if findings == 1 else "findings"
            print(f"{name}: FAIL ({findings} {label})")
        else:
            print(f"{name}: PASS (0 findings)")

    return exit_code


if __name__ == "__main__":
    sys.exit(main())
