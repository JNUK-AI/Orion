"""Two identical weighted seam positions remain equal after a common displacement."""

from z3 import And, Reals

a, b, w, shift, extra = Reals("a b w shift extra")
domain = And(w >= 0, w <= 1, a != b)
first = a*w + b*(1-w)
second = b + w*(a-b)
claim = first + shift == second + shift
witness = And(a == 1, b == 3, w == 0.5, shift == 2, extra == 1)
mutant = first + shift == second + shift + extra
