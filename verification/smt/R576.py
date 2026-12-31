"""At equal positive volume a shorter cylindrical muscle has a larger cross section."""

from z3 import And, Reals

short, long, area, other = Reals("short long area other")
domain = And(short > 0, long > short, area > 0, other > 0, area*short == other*long)
claim = area > other
witness = And(short == 1, long == 2, area == 4, other == 2)
mutant = area >= 2*other
