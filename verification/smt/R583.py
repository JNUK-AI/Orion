"""Translation of a parent preserves the relative distance between a fixed origin and a rigid attachment sample."""

from z3 import And, Reals

origin, point, delta = Reals("origin point delta")
offset = (point + delta) - (origin + delta)
domain = And(point >= origin, point <= origin + 1)
claim = offset == point - origin
witness = And(point == 1, origin == 0, delta == 1)
mutant = offset == point - (origin + delta)
