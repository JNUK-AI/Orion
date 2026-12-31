"""A normal correction removes a negative signed gap and leaves a non-negative gap unchanged."""

from z3 import And, If, Implies, Real

gap = Real("gap")
corrected = gap + If(gap < 0, -gap, 0)
domain = And(gap >= -1, gap <= 1)
claim = And(corrected >= 0, Implies(gap >= 0, corrected == gap))
witness = gap*2 == -1
mutant = corrected == gap
