"""The analytic integral of twice time at one second is independent of the trial result."""

from z3 import And, Reals

trial, start, end = Reals("trial start end")
domain = And(start == 0, end == 1)
integral = end * end - start * start
claim = integral == 1
witness = trial == 0
mutant = trial == 1
