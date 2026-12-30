"""Increasing the light response cannot darken the three discrete bands at a fixed shade strength."""

from z3 import And, If, Reals, RealVal

low, high, strength = Reals("low high strength")
domain = And(low >= -1, low < high, high <= 1, strength > 0, strength <= 1)


def brightness(cosine, middle):
    """Return the green multiplier away from the two filtered boundaries."""
    reduction = If(cosine < RealVal("-0.45"), 1, If(cosine < RealVal("0.1"), middle, 0))
    return 1 - strength * reduction


def ordered(middle):
    """Check the order and bounds of the two responses."""
    a = brightness(low, middle)
    b = brightness(high, middle)
    return And(a >= 0, a <= b, b <= 1)


claim = ordered(RealVal("0.65"))
witness = And(low == -1, high == 0, strength == 1)
mutant = ordered(RealVal("1.25"))
