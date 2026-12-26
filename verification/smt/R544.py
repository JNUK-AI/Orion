"""A sample at the common boundary of two adjacent cells belongs only to the second cell."""

from z3 import And, Ints, Not

low, edge, high, point = Ints("low edge high point")
domain = And(low < edge, edge < high, point >= low, point < high)
left = And(point >= low, point < edge)
right = And(point >= edge, point < high)
claim = And(left != right, (point == edge) == And(right, point <= edge))
witness = And(low == 0, edge == 1, high == 2, point == edge)
mutant = Not(And(point <= edge, right))
