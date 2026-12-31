"""A positive radial scale whose square equals rest length divided by current length preserves cylindrical volume."""

from z3 import And, Reals

rest, length, radius, scale = Reals("rest length radius scale")
domain = And(rest > 0, length > 0, radius > 0, scale > 0, scale * scale * length == rest)
claim = (radius * scale) * (radius * scale) * length == radius * radius * rest
witness = And(rest == 4, length == 1, radius == 2, scale == 2)
mutant = radius * radius * scale * length == radius * radius * rest
