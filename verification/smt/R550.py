"""A lower phase cannot move a later event ahead of an earlier boundary."""

from z3 import And, Ints, Or

time_a, time_b, phase_a, phase_b = Ints("time_a time_b phase_a phase_b")
domain = And(time_a >= 0, time_b >= 0, phase_a >= 0, phase_b >= 0)
first = Or(time_a < time_b, And(time_a == time_b, phase_a < phase_b))
claim = Or(time_a == time_b, first == (time_a < time_b))
witness = And(time_a == 1, time_b == 2, phase_a == 2, phase_b == 1)
mutant = Or(time_a == time_b, (phase_a < phase_b) == (time_a < time_b))
