"""A complete timed sequence that meets its duration limit reaches the specified rate."""

from z3 import And, Ints
n, ns = Ints("n ns")
domain = And(n > 0, ns > 0, ns*60 <= n*1000000000)
claim = (n*1000000000)/ns >= 60
witness = And(n == 60, ns == 1000000000)
mutant = (n*1000000000)/ns > 60
