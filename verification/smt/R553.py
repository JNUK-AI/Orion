"""Restoring a saved camera after a pan leaves its original position unchanged."""

from z3 import And, Ints

origin, current = Ints("origin current")
domain = And(origin >= -10000000, origin <= 10000000, current >= -10000000, current <= 10000000)
witness = And(origin == 1, current == 0)
saved, restored = Ints("saved restored")
domain = And(domain, saved == origin, restored == saved)
claim = restored == origin
mutant = current == origin
