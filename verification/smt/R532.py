"""A missing required capability prevents admission even if another capability matches."""

from z3 import And, Bool, If, Not, Or

module, schema = Bool("module"), Bool("schema")
missing = If(module, 0, 1) + If(schema, 0, 1)
domain = missing > 0
claim = Not(And(module, schema))
witness = And(module, Not(schema))
mutant = Not(Or(module, schema))
