// Copyright lowRISC contributors (OpenTitan project).
// Copyright zeroRISC Inc.
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

#include "sw/device/lib/base/status.h"

#include <ostream>
#include <stdint.h>
#include <tuple>

#include "gtest/gtest.h"

namespace status_unittest {
namespace {

TEST(Status, OkValues) {
  status_t status;

  // The no-argument form should have a value of zero.
  status = OK_STATUS();
  EXPECT_EQ(status_ok(status), true);
  EXPECT_EQ(status_err(status), absl_status_t::kOk);
  EXPECT_EQ(status.value, 0);

  // The one-argument form should have the value of the argument.
  status = OK_STATUS(5);
  EXPECT_EQ(status_ok(status), true);
  EXPECT_EQ(status_err(status), absl_status_t::kOk);
  EXPECT_EQ(status.value, 5);

  // Any negative value for OK is not permitted and will result
  // in an error value.
  status = OK_STATUS(-1);
  EXPECT_EQ(status_ok(status), false);
}

TEST(Status, ErrorValues) {
  int32_t arg;
  status_t status;
  bool err;
  const char *message;
  char mod_id[4]{};

  // The no-argument form should carry the line number on which the error
  // was created and a module-id of the first three letters of the filename.
  status = UNKNOWN();
  int32_t expected_line = __LINE__ - 1;
  err = status_extract(status, &message, &arg, mod_id);
  EXPECT_EQ(status_ok(status), false);
  EXPECT_EQ(status_err(status), absl_status_t::kUnknown);
  EXPECT_EQ(err, true);
  EXPECT_EQ(arg, expected_line);
  EXPECT_EQ(std::string(mod_id), "STA");

  // The one-argument form should carry the value of that argument.
  status = CANCELLED(1);
  err = status_extract(status, &message, &arg, mod_id);
  EXPECT_EQ(status_ok(status), false);
  EXPECT_EQ(status_err(status), absl_status_t::kCancelled);
  EXPECT_EQ(err, true);
  EXPECT_EQ(arg, 1);
  EXPECT_EQ(std::string(mod_id), "STA");
}

TEST(Status, ErrorValuesInModule) {
  int32_t arg;
  status_t status;
  bool err;
  const char *message;
  char mod_id[4]{};

  // Normally, MODULE_ID should be defined at the top of your file, thus
  // causing all uses of the error creation macros to substitute in your
  // module ID.  In this test, we're doing it here to override the
  // value for this test.
#define MODULE_ID MAKE_MODULE_ID('z', 'z', 'z')
  status = UNKNOWN();
  int32_t expected_line = __LINE__ - 1;
  err = status_extract(status, &message, &arg, mod_id);
  EXPECT_EQ(status_ok(status), false);
  EXPECT_EQ(status_err(status), absl_status_t::kUnknown);
  EXPECT_EQ(err, true);
  EXPECT_EQ(arg, expected_line);
  EXPECT_EQ(std::string(mod_id), "ZZZ");
}

// INTERNAL() passes __LINE__ as the argument, which status_create() stores in
// an 11-bit field (see status_t in status.h). The argument must never change
// the code.
constexpr int32_t kArgs[] = {
    0,      // No argument.
    1,      // Smallest line number.
    0x7ff,  // Largest line number that fits in the field.
    0x800,  // Smallest line number that does not fit.
    -1,     // All bits set.
};

// For static analysis, STATUS_CREATE in status.h assumes that
// status_err(status_create(code, ...)) == code. This test checks that
// assumption for every possible 5-bit code and every argument in kArgs.
TEST(Status, StatusCreateKeepsCode) {
  for (int code = 0; code <= 0x1f; ++code) {
    absl_status_t absl_status_code = static_cast<absl_status_t>(code);
    for (int32_t arg : kArgs) {
      status_t status = status_create(
          absl_status_code, MAKE_MODULE_ID('t', 's', 't'), __FILE__, arg);
      EXPECT_EQ(status_err(status), absl_status_code);
    }
  }
}

}  // namespace
}  // namespace status_unittest
