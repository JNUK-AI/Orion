"""At least four equal subdivisions of one unit keep each interval within one quarter."""

from z3 import And, Real

count = Real("count")
domain = And(count >= 4, count <= 16)
claim = 1 / count <= 1 / 4
witness = count == 4
mutant_domain = And(count >= 1, count <= 16)
