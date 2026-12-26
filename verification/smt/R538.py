"""An injective remap of two endpoints preserves a distinct pair in the copied network."""

from z3 import And, Ints

left, right, offset = Ints("left right offset")
domain = And(left > 0, right > left, offset > 0)
claim = left + offset < right + offset
witness = And(left == 1, right == 2, offset == 2)
mutant = left + offset < right
