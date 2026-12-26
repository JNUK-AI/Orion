"""The next compact allocation exceeds the last issued handle even after deletion."""

from z3 import And, Ints

live, last, issued = Ints("live last issued")
domain = And(live >= 0, last >= live, last < 4294967294, issued > 0, issued <= last)
claim = last + 1 > issued
witness = And(live == 2, last == 3, issued == 3)
mutant = live + 1 > issued
