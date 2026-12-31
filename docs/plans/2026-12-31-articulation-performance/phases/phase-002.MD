# Phase 2 — Worker and device computation

[Index](../PLAN.md) · [Dependency tracking and contact reuse](phase-001.MD) · [Frame publication and sustained motion](phase-003.MD)

Run independent contact work during drawing. Keep device buffers local to the renderer.

Enter after phase 1. Update the model and trace before the failing test.

## `ADD` `R587`

Orion shall complete independent surface tasks before publication and propagate worker failures to the caller.

Use `src/orion/Deformation.cpp` for the parallelPose change. Check independent outputs and an exception while other work remains. Include a separate solver obligation in `verification/smt/R587.py`. A failed or incomplete group cannot satisfy the publication condition.

## `ADD` `R588`

Orion shall support compute shaders for weighted deformation, muscle displacement, normal reconstruction and bone queries with a processor fallback.

Use `src/orion/graphics/PoseCompute.cpp` for the poseCompute change. Compare deformed positions, normals and bone queries with reference results. Check the context without compute support. Include a separate solver obligation in `verification/smt/R588.py`. A weighted displacement with equal contributions preserves the common displacement.

## Implementation and checks

Use a bounded group for independent surfaces and context-local compute shaders for device work. Keep at most ten symbols per leaf.

Document the proof limits in `verification/TCB.md`. A worker can outlive its input. Retain each candidate until the join and reject incomplete results. Restore the synchronous path for rollback. Keep the test and the threshold.

- [ ] Check each new objective in `projects/LegStudy/PerformanceTests.cpp`.
- [ ] Check legacy contact, layer and pose tests.
- [ ] Run the verification commands in the index and record the evidence before a commit.
