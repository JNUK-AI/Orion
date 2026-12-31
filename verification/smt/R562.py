"""The signed gap is negative exactly when the centre distance is less than the sum of the radii."""

from z3 import And, Reals

distance, left, right = Reals("distance left right")
domain = And(distance >= 0, left >= 0, right >= 0)
gap = distance - left - right
claim = (gap < 0) == (distance < left + right)
witness = And(distance == 3, left == 2, right == 1)
mutant = (gap <= 0) == (distance < left + right)
