"""A planar rotation with unit sine and cosine pair preserves squared segment length."""

from z3 import And, Reals

x, y, c, s = Reals("x y c s")
length = x*x + y*y
domain = And(length > 0, c*c + s*s == 1)
u, v = c*x - s*y, s*x + c*y
claim = u*u + v*v == length
witness = And(x == 3, y == 4, c == 3/5, s == 4/5)
mutant = u*u + (s*x - c*y)*(s*x - c*y) == length
