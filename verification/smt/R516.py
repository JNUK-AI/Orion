"""The absolute scalar error bounds the signed deviation in both directions."""

from z3 import Abs, And, Reals

value, reference = Reals("value reference")
delta = value - reference
domain = And(reference >= 0, reference <= 2)
error = Abs(delta)
claim = And(-error <= delta, delta <= error, error >= 0)
witness = delta < 0
mutant = delta == error
