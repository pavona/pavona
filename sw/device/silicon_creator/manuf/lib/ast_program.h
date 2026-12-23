// Copyright zeroRISC Inc.
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

#ifndef OPENTITAN_SW_DEVICE_SILICON_CREATOR_MANUF_LIB_AST_PROGRAM_H_
#define OPENTITAN_SW_DEVICE_SILICON_CREATOR_MANUF_LIB_AST_PROGRAM_H_

#include <stdbool.h>
#include <stdint.h>

#include "sw/device/lib/base/status.h"

status_t ast_program_init(bool verbose);
status_t ast_program_config(bool verbose);

#ifdef AST_PROGRAM_UNITTEST
void ast_write(uint32_t addr, uint32_t data);
#endif  // AST_PROGRAM_UNITTEST

#endif  // OPENTITAN_SW_DEVICE_SILICON_CREATOR_MANUF_LIB_AST_PROGRAM_H_
