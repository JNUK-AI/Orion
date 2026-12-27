"""Equal transfers conserve combined stock and a different measurement cannot discharge a floating bound."""

from z3 import And, Bool, Implies, Ints

sent, received, left, right, loss = Ints("sent received left right loss")
domain = And(
    sent >= 0, received >= 0, loss >= 0, left == -sent - loss, right == received
)
claim = (left + right + loss == 0) == (sent == received)
witness = And(sent == 4, received == 3, loss == 1)
mutant = left + right + loss == 0


target, measured = Ints("target measured")
indexed = Bool("indexed")
accepted = And(indexed, target == measured)
claim = And(claim, Implies(accepted, target == measured))
witness = And(witness, indexed, target != measured)
mutant = And(mutant, Implies(indexed, target == measured))
