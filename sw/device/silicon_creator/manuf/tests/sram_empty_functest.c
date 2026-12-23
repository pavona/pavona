// Copyright lowRISC contributors (OpenTitan project).
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

#include <stdint.h>

#include "sw/device/lib/runtime/log.h"
#include "sw/device/lib/testing/pinmux_testutils.h"
#include "sw/device/lib/testing/test_framework/check.h"
#include "sw/device/lib/testing/test_framework/ottf_console.h"
#include "sw/device/lib/testing/test_framework/ottf_test_config.h"
#include "sw/device/lib/testing/test_framework/status.h"
#include "sw/device/silicon_creator/manuf/lib/sram_start.h"

#include "hw/top_egret/sw/autogen/top_egret.h"

OTTF_DEFINE_TEST_CONFIG();

bool test_main(void) {
  // Initialize the pinmux (will setup UART0 pins).
  dif_pinmux_t pinmux;
  CHECK_DIF_OK(dif_pinmux_init(
      mmio_region_from_addr(TOP_EGRET_PINMUX_AON_BASE_ADDR), &pinmux));
  pinmux_testutils_init(&pinmux);
  // Initialize UART console.
  ottf_console_init();

  LOG_INFO("Hello OpenTitan! We are executing from SRAM.");

  // Make sure that the function returns so that the CRT can notify the host.
  return true;
}
