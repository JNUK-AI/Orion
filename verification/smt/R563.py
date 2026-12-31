"""Strictly separated projections of two intervals exclude a shared coordinate."""

from z3 import And, Implies, Not, Or, Reals

a, b, c, d, x = Reals("a b c d x")
domain = And(a <= b, c <= d)
shared = And(a <= x, x <= b, c <= x, x <= d)
claim = Implies(Or(b < c, d < a), Not(shared))
witness = And(a == 0, b == 1, c == 2, d == 3, x == 1)
mutant = Implies(Or(b <= c, d <= a), Not(shared))
