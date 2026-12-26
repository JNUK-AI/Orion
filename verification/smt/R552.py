"""Agreement on the two directed endpoints excludes a reversed link between distinct objects."""

from z3 import And, Ints, Not

west, east, start, end = Ints("west east start end")
domain = And(west != east, start == west, end == east)
claim = Not(And(start == east, end == west))
witness = And(west == 1, east == 2)
mutant = start < end
