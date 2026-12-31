"""The smaller of two signed gaps is non-negative exactly when both gaps permit the pose."""

from z3 import And, If, Reals

first, second, margin = Reals("first second margin")
domain = margin >= 0
worst = If(first < second, first, second) - margin
claim = (worst >= 0) == And(first >= margin, second >= margin)
witness = And(first == 2, second == 1, margin == 1)
mutant = (worst >= 0) == (first >= margin)
