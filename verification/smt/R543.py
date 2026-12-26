"""A failed tick preserves the committed index and a successful tick advances it once."""

from z3 import And, If, Ints

tick, accepted = Ints("tick accepted")
domain = And(tick >= 0, accepted >= 0, accepted <= 1)
claim = tick + accepted == If(accepted == 1, tick + 1, tick)
witness = And(tick == 7, accepted == 0)
mutant = tick + accepted == tick + 1
