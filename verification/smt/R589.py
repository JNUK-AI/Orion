"""One index in a nonempty update batch equals the last index."""

from z3 import And, Int, If, Sum
n = Int("n")
domain = And(n >= 1, n <= 8)
claim = Sum([If(i+1 == n, 1, 0) for i in range(8)]) == 1
witness = n == 8
mutant = Sum([If(i == n, 1, 0) for i in range(8)]) == 1
