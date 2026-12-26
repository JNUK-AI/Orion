"""An approved record has nonempty assumptions, approximation and proof boundary."""

from z3 import And, Ints

assumptions, scheme, scope = Ints("assumptions scheme scope")
domain = And(assumptions >= 1, scheme >= 1, scope >= 1)
claim = assumptions * scheme * scope > 0
witness = scheme == 3
mutant_domain = And(assumptions >= 1, scheme >= 1, scope >= 0)
