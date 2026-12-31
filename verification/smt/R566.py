"""A positive axial scale equal to the target divided by the current volume restores the target volume."""

from z3 import And, Reals

current, target = Reals("current target")
domain = And(current > 0, target > 0)
scale = target / current
claim = And(scale > 0, current * scale == target)
witness = And(current == 2, target == 3)
mutant = current * (current / target) == target
