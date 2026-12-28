"""A positive scale and translation preserve membership of a half-open interval."""

from z3 import And, Int, Ints

origin, current = Ints("origin current")
domain = And(origin >= -10000000, origin <= 10000000)
witness = And(origin == 1, current == 0)
scale = Int("scale")
domain = And(domain, scale > 0, current >= 0, current < 10)
claim = And(origin + scale * current >= origin, origin + scale * current < origin + scale * 10)
mutant = current > 0
