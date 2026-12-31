"""For a positive stiffness and layer thickness, pressure is non-negative, vanishes outside the layer and cannot increase with separation."""

from z3 import And, If, Implies, Reals

gap, wider, thickness, stiffness = Reals("gap wider thickness stiffness")
domain = And(gap >= 0, wider >= gap, thickness > 0, stiffness > 0)
pressure = If(gap < thickness, stiffness * (thickness - gap), 0)
later = If(wider < thickness, stiffness * (thickness - wider), 0)
claim = And(pressure >= later, later >= 0, Implies(gap >= thickness, pressure == 0))
witness = And(gap == 1, wider == 3, thickness == 2, stiffness == 4)
mutant = stiffness * (thickness - wider) >= 0
