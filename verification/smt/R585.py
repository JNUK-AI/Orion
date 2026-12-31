"""A changed contributing bit prevents reuse of a pose."""

from z3 import And, BitVecs, Implies

first, second, mask = BitVecs("first second mask", 8)
domain = mask != 0
equal = (first & mask) == (second & mask)
claim = Implies(((first ^ second) & mask) == 0, equal)
witness = And(first == 1, second == 5, mask == 3)
mutant = Implies(((first ^ second) & 1) == 0, equal)
