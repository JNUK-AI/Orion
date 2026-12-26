"""The combined limit admits equality and rejects each positive excess."""

from z3 import Abs, And, Not, Reals

floor, relative, ref, excess = Reals("floor relative ref excess")
domain = And(floor > 0, relative >= 0, excess > 0)
limit = floor + relative * Abs(ref)


def accepts(error):
    return error <= limit


claim = And(accepts(limit), Not(accepts(limit + excess)))
witness = And(ref == -1, relative > 0)
mutant_domain = And(floor > 0, relative >= 0, excess >= 0)
