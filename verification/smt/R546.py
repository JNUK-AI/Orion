"""Two writers cannot both hold authority over one field in an admitted group."""

from z3 import And, Bool, If, Not

first = Bool("first")
second = Bool("second")
writers = If(first, 1, 0) + If(second, 1, 0)
domain = writers >= 1
claim = (writers == 1) == Not(And(first, second))
witness = And(first, second)
mutant = (writers <= 2) == Not(And(first, second))
