# Phase 1 — Dependency tracking and contact reuse

[Index](../PLAN.md) · [Worker and device computation](phase-002.MD)

Retain an immutable surface only when its inputs match. Test the spatial queries against uncached geometry.

Enter after scope confirmation. Update the model and trace before the failing test.

## `ADD` `R585`

Orion shall reuse a surface only while all contributing joint transforms, response fields and contact frames remain unchanged.

Use `src/orion/Deformation.cpp` for the poseDependencies change. Change a contributor and a separate joint. Compare the retained immutable mesh and the recalculated mesh. Include a separate solver obligation in `verification/smt/R585.py`. A changed contributing bit prevents reuse of a pose.

## `ADD` `R586`

Orion shall reuse a cached distance query only for the same point on the same immutable bone.

Use `src/orion/BoneSurface.cpp` for the contactReuse change. Change the point and the bone independently. Compare corrected vertices with a cold solve. Include a separate solver obligation in `verification/smt/R586.py`. Matching bone identity and sample coordinate preserve a deterministic contact value.

## Implementation and checks

Track joint dependencies and indexed material samples in Orion Core. Store response channels in Leg Study. Keep at most ten symbols per leaf.

Document the proof limits in `verification/TCB.md`. A stale sample can move a contact plane. Match exact bone coordinates and retain the triangle test. Restore the synchronous path for rollback. Keep the test and the threshold.

- [ ] Check each new objective in `projects/LegStudy/PerformanceTests.cpp`.
- [ ] Check legacy contact, layer and pose tests.
- [ ] Run the verification commands in the index and record the evidence before a commit.
