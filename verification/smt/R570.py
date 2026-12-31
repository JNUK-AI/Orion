"""Linear pressure increases with compressive strain at a positive modulus and is zero without compression."""

from z3 import And, Reals

modulus, first, second = Reals("modulus first second")
domain = And(modulus > 0, first >= 0, first < second, second < 1)


def pressure(strain):
    """Return the linear pressure in pascals."""
    return modulus * strain


claim = And(pressure(0) == 0, pressure(first) < pressure(second), pressure(first) >= 0)
witness = And(modulus == 20000, first == 0, second == 0.25)
mutant = pressure(first) == modulus * first * first
