"""A migration needs a fresh destination, a valid map and a successful comparison."""

from z3 import And, Ints

free, valid, equal = Ints("free valid equal")
domain = And(*[And(value >= 0, value <= 1) for value in (free, valid, equal)])
claim = (free + valid + equal == 3) == And(free == 1, valid == 1, equal == 1)
witness = And(free == 1, valid == 1, equal == 1)
mutant = (free + valid == 2) == (free + valid + equal == 3)
