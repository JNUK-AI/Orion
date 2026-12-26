"""Distinct requirement numbers give distinct proof slots in the physical evidence register."""

from z3 import And, Ints

a, b = Ints("a b")
domain = And(a >= 319, b >= 319, a != b)
claim = a - 319 != b - 319
witness = And(a == 511, b == 521)
mutant = a % 10 != b % 10
