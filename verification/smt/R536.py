"""A stale generation keeps both the active snapshot and the installed revision."""

from z3 import And, If, Int

base, active, head, draft = [Int(key) for key in ("base", "active", "head", "draft")]
domain = And(base != head, draft != head, draft != active)
accept = base == head
claim = And(If(accept, draft, active) == active, If(accept, draft, head) == head)
witness = And(base == 1, active == 1, head == 2, draft == 3)
mutant_domain = And(draft != head, draft != active)
