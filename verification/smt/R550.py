"""A lower phase cannot move a later event ahead of an earlier boundary. A stale parent cannot install a second effect. A failed lower load blocks the next load."""

from z3 import And, Bool, If, Ints, Not, Or

time_a, time_b, phase_a, phase_b = Ints("time_a time_b phase_a phase_b")
domain = And(time_a >= 0, time_b >= 0, phase_a >= 0, phase_b >= 0)
first = Or(time_a < time_b, And(time_a == time_b, phase_a < phase_b))
claim = Or(time_a == time_b, first == (time_a < time_b))
witness = And(time_a == 1, time_b == 2, phase_a == 2, phase_b == 1)
mutant = Or(time_a == time_b, (phase_a < phase_b) == (time_a < time_b))

parent, installed = Ints("parent installed")
domain = And(domain, parent >= 0, installed >= parent)
published = If(parent == installed, 1, 0)
expected = If(installed > parent, 0, 1)
claim = And(claim, published == expected)
witness = And(witness, parent == 0, installed == 1)
mutant = And(mutant, If(parent <= installed, 1, 0) == expected)

lower, upper, limit = Ints("lower upper limit")
domain = And(domain, lower >= 0, upper >= 0, limit > 0)
admit = And(lower <= limit, upper <= limit)
claim = And(claim, Or(lower <= limit, Not(admit)))
witness = And(witness, lower == limit, upper == limit)
mutant = If(Bool("skip_lower"), Or(lower <= limit, upper > limit), mutant)
