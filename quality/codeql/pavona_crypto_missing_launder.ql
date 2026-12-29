// Copyright zeroRISC Inc.
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0
/**
 * @name Pavona Crypto Missing Launder
 * @description Identifies a HARDENED_CHECK that repeats an earlier guard in which a run-time value or a zero is not laundered.
 * @kind problem
 * @problem.severity error
 * @id cpp/pavona-crypto-missing-launder
 */

import cpp
import semmle.code.cpp.controlflow.Guards

/** A call to `launder32` or `launderw`. */
class Launder extends FunctionCall {
  Launder() { this.getTarget().getName() in ["launder32", "launderw"] }
}

/** The comparison made by `HARDENED_CHECK_EQ` or `HARDENED_CHECK_NE`. */
class HardenedCheck extends EqualityOperation {
  HardenedCheck() {
    exists(FunctionCall fc |
      fc.getTarget().getName() = "__builtin_constant_p" and this = fc.getArgument(0)
    )
  }
}

/** Gets the variables, functions and constants used in `cmp`, ignoring launders. */
string names(EqualityOperation cmp) {
  result =
    concat(Expr e, string name |
      e.getParent*() = cmp and
      not e instanceof Launder and
      (
        name = e.(Access).getTarget().getName() or
        name = e.(Call).getTarget().getName() or
        name = e.(Literal).getValue()
      )
    |
      name, "," order by name
    )
}

from EqualityOperation guard, HardenedCheck check, Expr operand
where
  guard.(GuardCondition).controls(check.getBasicBlock(), _) and
  not guard instanceof HardenedCheck and
  names(guard) = names(check) and
  operand = guard.getAnOperand() and
  // The compiler can also replace a zero by the value compared with it.
  (not operand.isConstant() or operand.getValue() = "0") and
  not operand.getAChild*() instanceof Launder
select operand, "Launder this value, or the compiler can fold $@.", check, "the hardened check"
