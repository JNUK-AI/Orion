"""Toggling a selected layer twice restores its visibility and leaves the other layers unchanged."""

from z3 import And, Bool, If, Implies, Ints, Not

selected, index = Ints("selected index")
visible = Bool("visible")
domain = And(0 <= selected, selected < 6, 0 <= index, index < 6)
once = If(index == selected, Not(visible), visible)
twice = If(index == selected, Not(once), once)
claim = And(twice == visible, Implies(index != selected, once == visible), Implies(index == selected, once != visible))
witness = And(selected == 3, index == 3, visible)
mutant = Not(visible) == once
