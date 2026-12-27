"""Unique authority and one matching leg per stock reject missing or repeated transfers."""

from z3 import And, Bool, If, Ints, Not

first = Bool("first")
second = Bool("second")
writers = If(first, 1, 0) + If(second, 1, 0)
domain = writers >= 1
claim = (writers == 1) == Not(And(first, second))
witness = And(first, second)
mutant = (writers <= 2) == Not(And(first, second))


debits, credits = Ints("debits credits")
domain = And(domain, debits >= 0, credits >= 0)
paired = And(debits == 1, credits == 1)
exact = And(debits + credits == 2, debits == credits)
claim = And(claim, paired == exact)
witness = And(witness, debits == 1, credits == 0)
mutant = And(mutant, (debits == 1) == exact)
