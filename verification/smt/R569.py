"""A separating projection of the four end sections separates every convex combination within the two spans."""

from z3 import And, Reals

a, b, c, d, t, u, gap = Reals("a b c d t u gap")
domain = And(0 <= t, t <= 1, 0 <= u, u <= 1, gap >= 0, a + gap <= c, a + gap <= d, b + gap <= c, b + gap <= d)
left = a * (1 - t) + b * t
right = c * (1 - u) + d * u
claim = left + gap <= right
witness = And(a == 0, b == 1, c == 4, d == 3, gap == 2, t == 1, u == 1)
mutant = left + 2 * gap <= right
