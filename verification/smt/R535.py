"""A failed directory barrier after replacement leaves the new root visible with uncertain durability."""

from z3 import And, Bool, If, Not

data, rename, barrier = Bool("data"), Bool("rename"), Bool("barrier")
visible = And(data, rename)
domain = And(visible, Not(barrier))
status = If(visible, If(barrier, 1, 2), 0)
claim = status == 2
witness = And(data, rename, Not(barrier))
mutant_domain = visible
