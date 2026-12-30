"""The nearest distinct covered sample keeps its identifier independently of contour opacity."""

from z3 import And, If, Ints, Reals

first, second = Ints("first second")
near_a, near_b, ink_a, ink_b = Reals("near_a near_b ink_a ink_b")
domain = And(
    first > 0, second > 0, first != second, near_a > 0, near_b > 0, near_a != near_b,
    ink_a >= 0, ink_a <= 1, ink_b >= 0, ink_b <= 1,
)


def nearest(a, b):
    """Use the larger reversed depth to select the covered identifier."""
    result = If(a > b, first, second)
    return And(If(near_a > near_b, result == first, result == second),
               result == If(b > a, second, first))


claim = nearest(near_a, near_b)
witness = And(near_a > near_b, ink_a == 1, ink_b == 0)
mutant = nearest(near_a * (1 - ink_a), near_b * (1 - ink_b))
