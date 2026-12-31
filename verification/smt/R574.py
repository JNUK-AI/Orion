"""Clamping relative to the bind angle preserves admissible angles and enforces both absolute limits."""

from z3 import And, If, Implies, Reals

lo, hi, rest, requested = Reals("lo hi rest requested")
domain = And(lo <= rest, rest <= hi, lo < hi)
lower, upper = lo - rest, hi - rest
delta = If(requested < lower, lower, If(requested > upper, upper, requested))
angle = rest + delta
claim = And(lo <= angle, angle <= hi, Implies(And(lower <= requested, requested <= upper), angle == rest + requested))
witness = And(lo == -45, hi == 70, rest == 21, requested == 65)
uncalibrated = rest + If(requested < lo, lo, If(requested > hi, hi, requested))
mutant = And(lo <= uncalibrated, uncalibrated <= hi)
