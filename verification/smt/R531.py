"""An omitted angle retains its previous valid value after an edit."""

from z3 import And, Bool, If, Implies, Not, Or, Real

previous, incoming = Real("previous"), Real("incoming")
present = Bool("present")


def valid(value):
    """Check the exact cone domain in degrees."""
    return Or(And(value >= 1, value < 90), value == 180)


domain = And(valid(previous), Implies(present, valid(incoming)))
candidate = If(present, incoming, previous)
claim = And(valid(candidate), Implies(Not(present), candidate == previous))
witness = And(Not(present), previous == 30)
mutant = Implies(Not(present), previous == 180)
