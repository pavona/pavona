// Copyright lowRISC contributors (OpenTitan project).
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

#include <stdnoreturn.h>

#include "sw/device/tests/crypto/otcrypto_interface.h"

noreturn void bare_metal_main(void);

// Simple main function so the linker doesn't discard the inerface struct.
noreturn void bare_metal_main(void) {
  (void)otcrypto;
  while (1) {
  }
}
