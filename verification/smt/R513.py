"""Equal debit and credit preserve the combined stock of two participants."""

from z3 import And, Reals

source, sink, debit, credit = Reals("source sink debit credit")
available = And(source >= debit, debit >= 0, credit >= 0, sink >= 0)
domain = And(available, debit == credit)
claim = (source - debit) + (sink + credit) == source + sink
witness = debit > 0
mutant_domain = available
