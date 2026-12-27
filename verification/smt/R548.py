"""Partial coverage cannot establish absence for an unlisted object. Invalid reports preserve the revision."""

from z3 import And, Bool, Bools, If, Int, Not

complete, available, known = Bools("complete available known")
domain = Not(known)
absent = And(available, complete, Not(known))
claim = Not(And(absent, Not(complete)))
witness = And(available, Not(complete))
mutant = Not(And(available, Not(known), Not(complete)))

valid = Bool("valid")
revision = Int("revision")
domain = And(domain, revision > 0)
published = If(valid, revision + 1, revision)
claim = And(claim, (published == revision) == Not(valid))
witness = And(witness, Not(valid), revision == 1)
mutant = And(mutant, (revision + 1 == revision) == Not(valid))
