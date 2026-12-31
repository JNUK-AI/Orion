"""Layer opacity scales each unit coverage within its bounds and preserves it at full opacity."""

from z3 import And, Implies, Reals

source, opacity = Reals("source opacity")
domain = And(0 <= source, source <= 1, 0 <= opacity, opacity <= 1)
result = source * opacity
claim = And(0 <= result, result <= source, Implies(opacity == 1, result == source), Implies(opacity == 0, result == 0))
witness = And(source * 2 == 1, opacity * 3 == 1)
mutant = opacity <= source
