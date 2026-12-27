"""Agreement on the two directed endpoints excludes a reversed link between distinct objects. A blocked ancestor prevents release. A dataset mismatch excludes a match. Different origins prevent a join. A different rule identity prevents approval."""

from z3 import And, Bool, If, Ints, Not, Or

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

dataset, requested, origin, previous = Ints("dataset requested origin previous")
same_feature = Bool("same_feature")
same_value = Bool("same_value")
match = And(same_feature, dataset == requested)
join = And(same_value, origin == previous)
claim = And(claim, Or(dataset == requested, Not(match)), Or(origin == previous, Not(join)))
witness = And(witness, dataset != requested, origin != previous, same_feature, same_value)
mutant = If(Bool("omit_dataset"), Or(dataset == requested, Not(same_feature)), mutant)
mutant = If(Bool("omit_origin"), Or(origin == previous, Not(same_value)), mutant)

recorded, active = Ints("recorded active")
requested_approval = Bool("requested_approval")
approved = And(requested_approval, recorded == active)
claim = And(claim, Or(recorded == active, Not(approved)))
witness = And(witness, requested_approval, recorded != active)
mutant = If(Bool("omit_rule"), Or(recorded == active, Not(requested_approval)), mutant)
