"""Sixty host periods and one hundred output periods span the same second on a common lattice."""

from z3 import And, Ints

host, output, scale = Ints("host output scale")
domain = And(scale > 0, host == 5 * scale, output == 3 * scale)
claim = 60 * host == 100 * output
witness = And(scale == 1, host == 5, output == 3)
mutant = 60 * host == 100 * output + scale - 1
