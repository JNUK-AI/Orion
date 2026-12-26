"""A scenario marker on either of two inputs prevents a historical result."""

from z3 import And, Ints

first, second = Ints("first second")
domain = And(first >= 0, second >= 0)
claim = (first + second == 0) == And(first == 0, second == 0)
witness = And(first == 0, second == 1)
mutant = (first + second == 0) == (first == 0)
