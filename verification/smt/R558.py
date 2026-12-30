"""An orthogonal planar rotation preserves the squared length of a joint offset."""

from z3 import And, Reals

x, y, cosine, sine = Reals("x y cosine sine")
domain = cosine**2 + sine**2 == 1
turned_x = x * cosine - y * sine
turned_y = x * sine + y * cosine
claim = turned_x**2 + turned_y**2 == x**2 + y**2
witness = And(x == 2, y == 1, cosine == 0, sine == 1)
mutant = turned_x**2 + (2 * turned_y)**2 == x**2 + y**2
