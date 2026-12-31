"""A bounded blend towards a smaller non-negative distance preserves the side of the contact plane and cannot increase the gap."""

from z3 import And, Reals

distance, goal, blend = Reals("distance goal blend")
domain = And(distance >= 0, goal >= 0, goal <= distance, blend >= 0, blend <= 1)
result = distance - blend * (distance - goal)
claim = And(result >= goal, result <= distance)
witness = And(distance == 2, goal == 1, blend == 0.5)
mutant = distance - 2 * blend * (distance - goal) >= 0
