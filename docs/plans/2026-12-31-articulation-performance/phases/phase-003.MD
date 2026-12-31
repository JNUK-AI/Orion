# Phase 3 — Frame publication and sustained motion

[Index](../PLAN.md) · [Worker and device computation](phase-002.MD)

Publish a coherent pose after the last input step. Check all controls on the reference device.

Enter after phase 2. Update the model and trace before the failing test.

## `ADD` `R589`

Orion shall mark the last fixed update for presentation while retaining all input steps.

Use `src/orion/Simulation.cpp` for the posePublication change. Drive eight ticks in one frame. Check one publication, paused steps and single ticks. Include a separate solver obligation in `verification/smt/R589.py`. One index in a nonempty update batch equals the last index.

## `ADD` `R590`

Leg Study shall sustain 60 distinct poses per second for each control on the reference graphics device.

Use `projects/LegStudy/Study.cpp` for the articulationRate change. Measure six moving series with synchronised rendering. Reject a stationary limb, an incomplete series and a slow series. Include a separate solver obligation in `verification/smt/R590.py`. A complete timed sequence that meets its duration limit reaches the specified rate.

## Implementation and checks

Use the presentation marker in Leg Study. Add a Release timing target alongside functional software checks. Keep at most ten symbols per leaf.

Document the proof limits in `verification/TCB.md`. Repeated frames can inflate the reported rate. Compare the actual positions before each timing sample. Restore the synchronous path for rollback. Keep the test and the threshold.

- [ ] Check each new objective in `projects/LegStudy/PerformanceTests.cpp`.
- [ ] Check legacy contact, layer and pose tests.
- [ ] Run the verification commands in the index and record the evidence before a commit.
