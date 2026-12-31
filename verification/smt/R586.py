"""Matching bone identity and sample coordinate preserve a deterministic contact value."""

from z3 import And, Function, Ints, IntSort
b, c, p, q = Ints("b c p q")
query = Function("query", IntSort(), IntSort(), IntSort())
domain = And(b == c, p == q)
claim = query(b, p) == query(c, q)
witness = And(p == 1, b == 2)
mutant = query(b, p) == query(c, q+1)
