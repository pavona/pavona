#!/usr/bin/env bash
# Copyright lowRISC contributors (OpenTitan project).
# Copyright zeroRISC Inc.
# Licensed under the Apache License, Version 2.0, see LICENSE for details.
# SPDX-License-Identifier: Apache-2.0

set -e

if [ $# != 2 ] || { [ "$2" != "pr" ] && [ "$2" != "nightly" ]; }; then
    echo >&2 "Usage: run-verilator-tests.sh top_name pr|nightly"
    echo >&2 "E.g. ./run-verilator-tests.sh egret pr"
    echo >&2 "pr runs the tests of PR CI."
    echo >&2 "nightly runs only the extra tests of the nightly workflow, not the pr ones."
    exit 1
fi

TOP_NAME=$1
MODE=$2

TESTS=(
    "//sw/device/tests:aes_smoketest_sim_verilator"
    "//sw/device/tests:uart_smoketest_sim_verilator"
    "//sw/device/tests:crt_test_sim_verilator"
    "//sw/device/tests:acc_randomness_test_sim_verilator"
    "//sw/device/tests:acc_irq_test_sim_verilator"
    "//sw/device/tests:kmac_mode_cshake_test_sim_verilator"
    "//sw/device/tests:kmac_mode_kmac_test_sim_verilator"
    "//sw/device/silicon_creator/lib/drivers:hmac_functest_sim_verilator"
    "//sw/device/silicon_creator/lib/drivers:uart_functest_sim_verilator"
    "//sw/device/silicon_creator/lib/drivers:retention_sram_functest_sim_verilator"
)

if [ "${TOP_NAME}" == "dragonfly" ]; then
    # only dragonfly has GCM hardware enabled
    TESTS+=("//sw/device/lib/crypto/drivers:aes_gcm_test_sim_verilator")
fi

if [ "${TOP_NAME}" == "egret" ]; then
    TESTS+=("//sw/device/silicon_creator/lib/drivers:alert_functest_sim_verilator")
    TESTS+=("//sw/device/tests:flash_ctrl_test_sim_verilator")
    TESTS+=("//sw/device/silicon_creator/rom:rom_epmp_test_sim_verilator")
    TESTS+=("//sw/device/tests:usbdev_test_sim_verilator")
    # TODO: these two tests hang on Dragonfly.
    TESTS+=("//sw/device/silicon_creator/lib/drivers:watchdog_functest_sim_verilator")
    TESTS+=("//sw/device/silicon_creator/lib:irq_asm_functest_sim_verilator")
fi

# Nightly runs additional tests that we do not want to run for each PR.
NIGHTLY_TESTS=()
if [ "${TOP_NAME}" == "dragonfly" ]; then
    NIGHTLY_TESTS+=("//sw/device/tests:csrng_kat_test_sim_verilator")
    NIGHTLY_TESTS+=("//sw/device/tests:aes_masking_off_test_sim_verilator")
fi

# For nightly, replace TESTS with NIGHTLY_TESTS.
if [ "${MODE}" == "nightly" ]; then
    if [ ${#NIGHTLY_TESTS[@]} == 0 ]; then
        echo "No nightly tests for ${TOP_NAME}, nothing to run."
        exit 0
    fi
    TESTS=("${NIGHTLY_TESTS[@]}")
fi

# Increase the test_timeout due to slow performance on CI

./bazelisk.sh test \
    --//hw/top="${TOP_NAME}" \
    --build_tests_only=true \
    --test_timeout=2400,2400,4000,-1 \
    --local_test_jobs=8 \
    --local_resources=cpu=8 \
    --test_tag_filters=verilator,-broken \
    --test_output=errors \
    --//hw:verilator_options=--threads,1 \
    --//hw:make_options=-j,8 \
    "${TESTS[@]}"
