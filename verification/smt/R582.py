"""The squared distance along a tangent segment cannot decrease below the squared radius at its foot."""

from z3 import And, Reals

radius, travel, length = Reals("radius travel length")
distance = radius * radius + travel * travel * length * length
domain = And(radius > 0, length > 0, travel >= 0, travel <= 1)
claim = distance >= radius * radius
witness = And(radius == 2, length == 1, travel == 1)
mutant = distance == radius * radius
