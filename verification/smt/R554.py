"""An absent grant preserves the prior identifier for a proposed change."""

from z3 import And, Bool, If, Ints, Not

origin, current = Ints("origin current")
domain = And(origin >= 0, origin <= 4096, current >= 0, current <= 4096)
witness = And(origin == 1, current == 0)
allowed = Bool("allowed")
domain = And(domain, Not(allowed))
claim = If(allowed, current, origin) == origin
mutant = current == origin
