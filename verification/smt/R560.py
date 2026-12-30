"""The clamped target distance satisfies both triangle inequalities for positive link lengths."""

from z3 import Abs, And, If, Reals

first, second, target = Reals("first second target")
domain = And(first > 0, second > 0, target >= 0)
low, high = Abs(first - second), first + second
reach = If(target < low, low, If(target > high, high, target))
claim = And(reach >= low, reach <= high)
witness = And(first == 3, second == 1, target == 0)
mutant = If(target > high, high, target) >= low
