"""A failed or incomplete group cannot satisfy the publication condition."""

from z3 import And, Implies, Ints, Not
count, done, failures = Ints("count done failures")
domain = And(count > 0, done >= 0, done <= count, failures >= 0, failures <= done)
publish = And(done == count, failures == 0)
claim = Implies(publish, done - failures == count)
witness = And(done == count, failures == 0)
mutant = Implies(done == count, done - failures == count)
