"""Projection of the trial shear magnitude onto the Coulomb interval limits traction and preserves all admissible magnitudes."""

from z3 import And, If, Implies, Reals

pressure, friction, trial = Reals("pressure friction trial")
domain = And(pressure >= 0, friction >= 0, trial >= 0)
limit = pressure * friction
traction = If(trial > limit, limit, trial)
claim = And(traction >= 0, traction <= limit, Implies(trial <= limit, traction == trial))
witness = And(pressure == 6, friction == 0.5, trial == 5)
mutant = trial <= limit
