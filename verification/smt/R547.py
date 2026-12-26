"""A failed attempt followed by success and a duplicate request applies the amount once."""

from z3 import And, Bool, BoolVal, If, Ints

stock, amount, tick, end = Ints("stock amount tick end")
domain = And(stock >= amount, amount >= 0, tick >= 0, end > tick)
accepted = Bool("accepted")
domain = And(domain, accepted == BoolVal(False))
failed = If(accepted, stock - amount, stock)
published = If(end > tick, failed - amount, failed)
clock = If(end > tick, end, tick)
retry = If(clock == tick, published - amount, published)
claim = retry == stock - amount
witness = And(stock == 9, amount == 4, tick == 0, end == 1)
mutant = If(clock <= end, published - amount, published) == stock - amount
