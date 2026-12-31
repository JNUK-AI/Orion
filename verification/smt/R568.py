"""Quadratic lift for a fixed positive reach decreases with increasing gap inside the influence region and vanishes outside it."""

from z3 import And, If, Reals

reach, near, far, remote = Reals("reach near far remote")
domain = And(reach > 0, near < far, far < reach, remote >= reach)


def lift(gap):
    """Return the scalar displacement for a section facing the skin."""
    return If(gap < reach, (reach - gap) * (reach - gap) / (2 * reach), 0)


claim = And(lift(near) > lift(far), lift(far) > 0, lift(remote) == 0)
witness = And(reach == 3, near == 1, far == 2, remote == 4)
mutant = And(lift(near) > lift(far), (reach - remote) * (reach - remote) == 0)
