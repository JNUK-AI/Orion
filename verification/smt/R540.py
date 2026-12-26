"""A common change of origin preserves the difference between two points."""

from z3 import And, Reals

first, second, origin = Reals("first second origin")
domain = And(second > first, origin > 0)
claim = (second - origin) - (first - origin) == second - first
witness = And(origin == 6400000, first == origin, second == first + 1)
mutant = (second - origin) - 2 * (first - origin) == second - first
