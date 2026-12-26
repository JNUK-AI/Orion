# Phase F · Exact communication at host boundaries

## Executive Summary

Jonathan Noble approved decision 004 for Phase F on 26 December 2026.
Orion now compiles a bounded communication schedule for participants with different periods.
A failed operation leaves the previous tick available for retry. The existing Play clock and physics implementation remain unchanged.

## Architecture and ownership

[Roadmap](../architecture/2026-12-26-world-roadmap.md) · [Resolution history](../../../../Resolution/docs/reports/commits/2026-12-26-architecture-f.md)

`R542` adds a [schedule](../../../include/orion/Schedule.h) alongside the host clock in `R327`.
The [compiler](../../../src/orion/Schedule.cpp) reduces each fraction before computing the least common multiple of the denominators and 60.
Each participant declares its input period, output period, maximum step, step unit, phase and key.
A participant can require exact samples or hold the last sample. The compiler checks the whole horizon before execution.

```mermaid
flowchart LR
    Plan[Periods and events] --> Check{All boundaries reachable?}
    Check -->|No| Reject[Reject plan]
    Check -->|Yes| Tick[Copy participant state]
    Tick --> Run{Complete tick?}
    Run -->|Yes| Commit[Publish and advance]
    Run -->|No| Retry[Keep previous state]
```

![Schedule execution](figures/2026-12-26-architecture-f.svg)

## Exact timing equations

For a common rate $D$, one host interval has $D/60$ units and one fast interval has $D/100$ units.
The fixture uses 2100 units per second. The events at one quarter and one seventh of a second occur at units 525 and 300.
The host alone coincides with only 20 of the 100 fast boundaries.

At a shared time, complete all integration first. Order communication by phase and key.
For one participant, publish the completed output before sampling the next input.
Sample at zero and exclude the horizon from input sampling. The last tick includes events at the horizon.
Intermediate outputs stay private until the whole host tick succeeds.

The pilot limits one program to 60000 host ticks, 64 participants and 250000 instructions.
The common rate cannot exceed 1000000000 units per second.
The caller supplies one common origin. Keep floating fractions inside local numerical work.

## Verification results and recovery

`R543` uses the opening integer tick from the host. Pause and manual preview retain the contracts of `R04` and `R14`.
A refusal or exception discards the staged value. Retry with the same clock and committed state.
Keep external effects out of the callback. The schedule does not roll back unrelated systems.

[Tests](../../../tests/CoreScheduleTests.cpp) compare reversed declarations and require 60 and 100 publications.
They cover input support, nonaligned events, overflow, invalid periods, rollback and a real paused Play session.
The existing water publication path in `R315` remains separate. See the [proof boundary](../../../verification/TCB.md#scenario-and-historical-time).
