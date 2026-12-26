"""Halving a positive step twice strictly reduces linear and quadratic errors."""

from z3 import And, Real

step = Real("step")
domain = And(step > 0, step <= 1)
half = step / 2
fine = step / 4
claim = And(
    step > half, half > fine, step * step > half * half, half * half > fine * fine
)
witness = step == 1
mutant_domain = And(step >= 0, step <= 1)
