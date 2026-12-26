"""The open upper endpoint rejects a right angle and permits an omnidirectional light."""

from z3 import And, Or, Real

angle = Real("angle")
domain = Or(angle == 90, angle == 180)
claim = Or(And(angle >= 1, angle < 90), angle == 180) == (angle == 180)
witness = angle == 90
mutant = Or(And(angle >= 1, angle <= 90), angle == 180) == (angle == 180)
