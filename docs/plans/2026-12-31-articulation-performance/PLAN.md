# Articulation performance

| Field | Value |
|---|---|
| Slug | `articulation-performance` |
| Change | Performance |
| Date | 2026-12-31 |
| Baseline | `82bc234407863064dfe9318aa2805c51e5a09344` with Leg Study |
| Capture | Confirmed |
| Regions | 6 |
| Requirements | 6 additions, no deletions or replacements |
| Phases | 3 |

## Scope

The initial measurement showed 19 to 21 completed poses per second. Restore interactive motion on the `Radeon RX 9060 XT`. Keep the current contact checks, the 60 Hz input clock, existing worlds and the software path. The study uses one free leg. Exclude a planted foot and changes to other anatomy projects.

Use the Release player path at 1440 × 900 with four samples per pixel. Require 60 distinct moving frames per second for at least 10 s per control. Check all rolling groups of 60 frames and the 95th percentile against 1000/60 ms. Keep camera movement independent. The proof boundary in [TCB](../../../verification/TCB.md) covers mathematical invariants. The timing test needs a physical device.

## Regions and requirement changes

| Region | Action | Requirement | Owner | Protected behaviour |
|---|---|---|---|---|
| poseDependencies | `ADD` | `R585` — Orion shall reuse a surface only while all contributing joint transforms, response fields and contact frames remain unchanged. | `src/orion/Deformation.cpp` | `R576` |
| contactReuse | `ADD` | `R586` — Orion shall reuse a cached distance query only for the same point on the same immutable bone. | `src/orion/BoneSurface.cpp` | `R581` |
| parallelPose | `ADD` | `R587` — Orion shall complete independent surface tasks before publication and propagate worker failures to the caller. | `src/orion/Deformation.cpp` | `R583` |
| poseCompute | `ADD` | `R588` — Orion shall support compute shaders for weighted deformation, muscle displacement, normal reconstruction and bone queries with a processor fallback. | `src/orion/graphics/PoseCompute.cpp` | `R584` |
| posePublication | `ADD` | `R589` — Orion shall mark the last fixed update for presentation while retaining all input steps. | `src/orion/Simulation.cpp` | `R04` |
| articulationRate | `ADD` | `R590` — Leg Study shall sustain 60 distinct poses per second for each control on the reference graphics device. | `projects/LegStudy/Study.cpp` | `R574` |

## Sequence

```mermaid
flowchart LR
    A[Model and cache] --> B[Workers and compute] --> C[Presentation and measurement]
```

1. [Dependency tracking and contact reuse](./phases/phase-001.MD)
2. [Worker and device computation](./phases/phase-002.MD)
3. [Frame publication and sustained motion](./phases/phase-003.MD)

## Verification

Update [Orion.sysml](../../../model/Orion.sysml) before the implementation of each behaviour. Use the existing Vanguard profile and its eleven test categories. Run the complete checks before handoff.

```sh
cmake --preset dev
cmake --build --preset dev
cmake --build --preset dev --target verify_all
ctest --preset headless
cmake --preset release -B build/leg -DORION_EXTENSION="$PWD/projects/LegStudy/Study.cpp"
cmake --build build/leg --target check-articulation
```
