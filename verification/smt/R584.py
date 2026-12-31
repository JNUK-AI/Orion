"""A deep layer switch leaves the independent superficial coverage unchanged."""

from z3 import And, Bool, If, Not, Reals

deep = Bool("deep")
outer, inner = Reals("outer inner")
before = outer + If(deep, inner, 0)
after = outer + If(Not(deep), inner, 0)
domain = And(outer >= 0, outer <= 1, inner >= 0, inner <= 1)
claim = before + after == 2*outer + inner
witness = And(deep, outer == 1, inner == 1)
mutant = before + after == outer + inner
