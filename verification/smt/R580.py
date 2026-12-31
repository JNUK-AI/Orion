"""A convex attachment update reaches its target at unit weight and preserves the free position at zero weight."""

from z3 import And, Implies, Reals

weight, free, target = Reals("weight free target")
result = free + weight * (target - free)
domain = And(weight >= 0, weight <= 1)
claim = And(Implies(weight == 1, result == target), Implies(weight == 0, result == free), (result-free)*(result-target) <= 0)
witness = And(weight*2 == 1, free == 1, target == 3)
mutant = result == free
