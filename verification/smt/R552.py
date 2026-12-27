"""Agreement on the two directed endpoints excludes a reversed link between distinct objects. A blocked ancestor prevents release."""

from z3 import And, Bool, If, Ints, Not

west, east, start, end = Ints("west east start end")
domain = And(west != east, start == west, end == east)
claim = Not(And(start == east, end == west))
witness = And(west == 1, east == 2)
mutant = start < end

source = Bool("source")
intermediate = Bool("intermediate")
leaf = Bool("leaf")
released = And(leaf, And(intermediate, source))
claim = And(claim, Not(And(released, Not(source))))
witness = And(witness, source, intermediate, leaf)
mutant = If(Bool("omit_ancestor"), Not(And(leaf, intermediate, Not(source))), mutant)
