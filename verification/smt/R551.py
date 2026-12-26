"""Two exact local accounts conserve their combined stock if the interface amounts match."""

from z3 import And, Ints

sent, received, left, right, loss = Ints("sent received left right loss")
domain = And(sent >= 0, received >= 0, loss >= 0, left == -sent - loss, right == received)
claim = (left + right + loss == 0) == (sent == received)
witness = And(sent == 4, received == 3, loss == 1)
mutant = left + right + loss == 0
