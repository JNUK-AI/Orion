"""A weighted displacement with equal contributions preserves the common displacement."""

from z3 import And, Reals
a, b, w = Reals("a b w")
domain = And(w >= 0, w <= 1, a == b)
claim = w*a + (1-w)*b == a
witness = And(w == 0, a == 2)
mutant = w*a + w*b == a
