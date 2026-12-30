"""Clamping a signed hinge angle respects both limits and leaves admissible angles unchanged."""

from z3 import And, If, Implies, Reals

low, high, angle = Reals("low high angle")
domain = And(low <= 0, high >= 0, low < high)
bounded = If(angle < low, low, If(angle > high, high, angle))
claim = And(bounded >= low, bounded <= high, Implies(And(angle >= low, angle <= high), bounded == angle))
witness = And(low == -1, high == 1, angle == 2)
mutant = If(angle < low, low, angle) <= high
