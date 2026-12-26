"""A positive absolute tolerance gives a positive bound even at a zero reference."""

from z3 import Abs, And, Reals

floor, relative, ref = Reals("floor relative ref")
domain = And(floor > 0, relative >= 0)
claim = floor + relative * Abs(ref) > 0
witness = ref == 0
mutant = relative * Abs(ref) > 0
