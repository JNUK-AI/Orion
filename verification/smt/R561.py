"""Normalised non-negative influences reproduce a common coordinate when their sum is positive."""

from z3 import And, Reals

a, b, c, d, position = Reals("a b c d position")
total = a + b + c + d
domain = And(a >= 0, b >= 0, c >= 0, d >= 0, total > 0)
weighted = a * position + b * position + c * position + d * position
claim = weighted / total == position
witness = And(a == 2, b == 1, c == 1, d == 0, position == 3)
mutant = weighted == position
