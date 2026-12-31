# Interactive Leg Study

| Field | Value |
|---|---|
| Slug | `leg-study` |
| Change | Feature |
| Date | 2026-12-31 |
| Baseline | `82bc234` |
| Capture | Approved |
| Region | One opt-in player project |
| Changes | Four additions, no replacements or retirements |
| Phases | Two |

## Concept and compatibility

Inspect the right leg in a free pose with a fixed pelvis. Move each joint independently and compare the anatomy at the same pose.
Use metres, degrees and the existing 60 Hz simulation. Retain the default editor and the current walking contracts.

Exclude ground contact, walking, clinical force estimates and changes to Resolution.
Reuse the Orion skeleton, skin and muscle interfaces. Place the anatomy data and controls in `projects/LegStudy`.
Record the limits of the proofs in `verification/TCB.md`.

## Region and impact

| Region | Owner | Existing contracts | New leaves |
|---|---|---|---|
| Free posing | `projects/LegStudy` | Preserve `R10`, `R22` and `R558` to `R573` | `R574` to `R577` |

```mermaid
flowchart LR
    A[Model and controls] --> B[Joint transforms] --> C[Muscle and skin views] --> D[Player and regression checks]
```

| Phase | Work | Leaves | Dependency |
|---|---|---|---|
| [001](phases/phase-001.MD) | Model and joint motion | `R574`, `R575` | Baseline |
| [002](phases/phase-002.MD) | Deformation and player | `R576`, `R577` | 001 |

## Requirements

| Action | Leaf | Parent | Requirement | New project component | Verification |
|---|---|---|---|---|---|
| `ADD` | `R574` | None | The player shall control right hip flexion, abduction, rotation, knee flexion, ankle angle and toe bend within joint limits. | `Controls.cpp` | `LegControls`, Z3 |
| `ADD` | `R575` | None | The leg shall move the kneecap with knee flexion and retain the lengths of the long bones. | `Rig.cpp` | `LegBones`, Z3 |
| `ADD` | `R576` | None | The muscles shall follow their attachments and change thickness with path length. | `Muscles.cpp` | `LegMuscles`, Z3 |
| `ADD` | `R577` | None | The study shall show bones, muscles and continuous skin at the same pose. | `Study.cpp` | `LegLayers`, Z3 |

## Handoff

Update `model/Orion.sysml` first. Run the new tests before implementation. Use the project root for these commands.

```sh
cmake --preset dev
cmake --build --preset dev
cmake --build --preset dev --target check-format check-source trace api verify_all
ctest --preset headless
python3 tools/vanguard/vanguard.py ste100 . build/dev
python3 tools/vanguard/vanguard.py code-standards . build/dev
python3 tools/vanguard/vanguard.py test-matrix . build/dev
python3 tools/vanguard/vanguard.py sysml-verify . build/dev
```

Include the measurements and two diagrams in the engineering report for any substantive commit.
