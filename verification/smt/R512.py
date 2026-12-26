"""Matching all seven powers excludes a mismatch on any axis."""

from z3 import Abs, And, Ints, Sum

left = Ints("l m t i k n j")
right = Ints("a b c d e f g")
errors = [Abs(a - b) for a, b in zip(left, right)]
domain = Sum(errors) == 0
claim = And(*[a == b for a, b in zip(left, right)])
witness = left[0] == 1
mutant_domain = Sum(errors[1:]) == 0
