"""Nearest visible depth selection is independent of submission order for distinct depths. Each admitted stream fits the signed byte limit."""

from z3 import And, Bool, Bools, If, Implies, Ints, Not, Or

a, b, da, db = Ints("id_a id_b depth_a depth_b")
va, vb = Bools("visible_a visible_b")


def pick(submitted_first, submitted_second, depth_test):
    """Resolve two fragments in submission order, retaining each ID with its depth and visibility."""
    first, d1, v1 = submitted_first
    second, d2, v2 = submitted_second
    base = If(v1, first, 0)
    return If(And(v2, Or(Not(v1), Not(depth_test), d2 < d1)), second, base)


def correct(test):
    fragment_a = (a, da, va)
    fragment_b = (b, db, vb)
    ab = pick(fragment_a, fragment_b, test)
    ba = pick(fragment_b, fragment_a, test)
    return And(
        ab == ba,
        (ab == 0) == Not(Or(va, vb)),
        Implies(And(va, vb), ab == If(da < db, a, b)),
    )


domain = And(a > 0, b > 0, a != b, da != db, da >= 0, db >= 0)
claim = correct(True)
witness = And(va, vb, da < db)
mutant = correct(False)

vertices, limit = Ints("vertices limit")
domain = And(domain, vertices >= 0, limit == 2147483647)
enabled = Bool("binding")
accepted = vertices <= limit / 12
stride = If(And(enabled, vertices <= limit / 64), 64, 12)
claim = And(claim, Implies(accepted, vertices * stride <= limit))
witness = And(witness, enabled, vertices == 33554433)
mutant = If(
    Bool("ignore_stride"),
    Implies(accepted, vertices * If(enabled, 64, 12) <= limit),
    mutant,
)
