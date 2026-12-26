"""Two serial writers with the same parent can publish only one successor."""

from z3 import And, If, Int, Not

base, head, first = Int("base"), Int("head"), Int("first")
domain = And(base >= 0, head >= 0, first > head)
accepted = head == base
next_head = If(accepted, first, head)
claim = Not(And(accepted, next_head == base))
witness = And(base == 1, head == 1, first == 2)
mutant = Not(And(accepted, head == base))
