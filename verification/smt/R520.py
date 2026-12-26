"""One invalid component prevents replacement of the complete state."""

from z3 import And, Bools, If, Ints, Not

first, last = Bools("first last")
old, new = Ints("old new")
domain = And(Not(last), old != new)
claim = If(And(first, last), new, old) == old
witness = first
mutant = If(first, new, old) == old
