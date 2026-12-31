# Phase 001 — Model and joint motion

[Plan](../PLAN.md) · [Phase 002](phase-002.MD)

## Free posing

Start with the verified walking baseline. Connect six controls to bounded joint angles. Build a parent-first skeleton from the atlas landmarks. Measure the bone lengths in combined poses.

| Action | Leaf | Parent | Requirement | New project component | Verification |
|---|---|---|---|---|---|
| `ADD` | `R574` | None | The player shall control right hip flexion, abduction, rotation, knee flexion, ankle angle and toe bend within joint limits. | `Controls.cpp` | `LegControls`, Z3 |
| `ADD` | `R575` | None | The leg shall move the kneecap with knee flexion and retain the lengths of the long bones. | `Rig.cpp` | `LegBones`, Z3 |

## Model and implementation

Add player allocations and verification objectives in `model/Orion.sysml` before implementation.
Keep the project dependency on Orion core. Add the proof assumptions to `verification/TCB.md`.
Use the four independent leaves. Retain the existing contracts and source inventories.
Limit each requirement to ten direct symbols in its component.

| Work | Target | Test objective |
|---|---|---|
| `ADD` `R574` | `projects/LegStudy/Controls.cpp` | Clamp motion on each axis. Reverse at a limit, preserve the other axes and reset the pose. |
| `ADD` `R575` | `projects/LegStudy/Rig.cpp` | Measure the femur and shin through combined rotations. Track the patella relative to the thigh. |

## Verification and exit

Use the named GoogleTest suites and matching Z3 modules under `verification/smt`.
Run the [handoff commands](../PLAN.md#handoff) with all eleven test categories.
Require passing controls, the baseline walking tests, coverage and no new waivers.
Check the optional extension in the player before handoff.

## Risk and rollback

Separate kneecap tracking from shin rotation to avoid rigid attachment to the shin. Disable the extension to return to the default player. Preserve existing worlds.
