# Phase J · Assurance for a shared boundary

## Executive Summary

Jonathan Noble approved decision 010 for Phase J on 26 December 2026.
A pair of stores can balance locally and disagree about their transfer.
The review keeps each original result and reports the paths to changed inputs.

## Architecture and evidence

[Roadmap](../architecture/2026-12-26-world-roadmap.md) · [Water trial](../../../../Resolution/docs/reports/commits/2026-12-26-architecture-j.md)

The [review](../../../verification/assurance.py) compares each recorded dependency with its current version.
An assumption needs a checked condition or a reference to an upstream guarantee. Otherwise it remains open.
A changed input gives a stale verdict. A failed check contradicts a claim. A timeout gives an unknown result.

```mermaid
flowchart LR
    Record[Original result] --> Compare{Current versions?}
    Compare -->|No| Stale[Report each path]
    Compare -->|Yes| Check[Check premises and result]
    Check --> Decision[Review required claims]
```

![Review](figures/2026-12-26-architecture-j.svg)

## Equation and scope

For `R551` the [accounts](../../../include/orion/Assurance.h) use $r=S_1-S_0-I+O+L$.
Each term is an exact integer. Zero tolerance detects a difference of one unit.
Check the port, interval, boundary and transferred amount before accepting both residuals.

## Results and recovery

Run `ctest --preset headless -R '^(Design[.]Assurance|AccountComposition[.])'`.
The [control](../../../verification/history-assurance.json) retains the original revision of `R02`.
Its bounded result excludes gesture detection. The new checks leave the old record intact.
Hold publication until each required result has current evidence and all assumptions have support.
See the [verification boundary](../../../verification/TCB.md).
