"""Partial coverage cannot establish absence for an unlisted object."""

from z3 import And, Bools, Not

complete, available, known = Bools("complete available known")
domain = Not(known)
absent = And(available, complete, Not(known))
claim = Not(And(absent, Not(complete)))
witness = And(available, Not(complete))
mutant = Not(And(available, Not(known), Not(complete)))
