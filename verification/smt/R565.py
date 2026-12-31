"""An accepted candidate satisfies both the reach tolerance and the clearance bound. A rejected candidate preserves the previous coordinate."""

from z3 import And, If, Implies, Not, Reals

old, candidate, error, tolerance, gap = Reals("old candidate error tolerance gap")
domain = And(error >= 0, tolerance >= 0)
accepted = And(error <= tolerance, gap >= 0)
result = If(error > tolerance, old, If(gap < 0, old, candidate))
claim = And(Implies(accepted, result == candidate), Implies(Not(accepted), result == old))
witness = And(old == 0, candidate == 1, tolerance == 1, error == 1, gap == 0)
mutant = Implies(Not(accepted), If(error > tolerance, old, candidate) == old)
