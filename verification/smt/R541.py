"""The difference between absolute and reference pressure recovers the gauge reading."""

from z3 import And, Reals

gauge, reference = Reals("gauge reference")
domain = And(reference > 0, gauge >= -reference)
claim = gauge + reference - reference == gauge
witness = And(gauge == 10000, reference == 95000)
mutant = 2 * gauge + reference - reference == gauge
