# Phase 002 — Deformation and player

[Plan](../PLAN.md) · [Phase 001](phase-001.MD)

## Free posing

Use the joint transforms from phase 001. Bind the skin and muscle surfaces. Sample the muscle paths and apply transverse displacement. Check all views in the player.

| Action | Leaf | Parent | Requirement | New project component | Verification |
|---|---|---|---|---|---|
| `ADD` | `R576` | None | The muscles shall follow their attachments and change thickness with path length. | `Muscles.cpp` | `LegMuscles`, Z3 |
| `ADD` | `R577` | None | The study shall show bones, muscles and continuous skin at the same pose. | `Study.cpp` | `LegLayers`, Z3 |

## Model and implementation

Add player allocations and verification objectives in `model/Orion.sysml` before implementation.
Keep the project dependency on Orion core. Add the proof assumptions to `verification/TCB.md`.
Use the four independent leaves. Retain the existing contracts and source inventories.
Limit each requirement to ten direct symbols in its component.

| Work | Target | Test objective |
|---|---|---|
| `ADD` `R576` | `projects/LegStudy/Muscles.cpp` | Compare flexor and extensor paths, attachments and transverse deformation through a knee bend. |
| `ADD` `R577` | `projects/LegStudy/Study.cpp` | Cycle the views without pose drift. Check connectivity and shared surface edges after combined rotations. |

## Verification and exit

Use the named GoogleTest suites and matching Z3 modules under `verification/smt`.
Run the [handoff commands](../PLAN.md#handoff) with all eleven test categories.
Require passing controls, the baseline walking tests, coverage and no new waivers.
Check the optional extension in the player before handoff.

## Risk and rollback

Check the skin edge counts and compare attachment points at both limits to detect separation. Disable the extension to return to the default player. Preserve existing worlds.
