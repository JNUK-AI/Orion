# Phase H · Atomic exchange

## Executive Summary

Jonathan Noble approved decision 006 for Phase H on 26 December 2026.
Orion now checks a scripted exchange before it publishes any participant state.
The trial operates on one thread. Physics implementation remains on hold.

## Architecture and ownership

[Roadmap](../architecture/2026-12-26-world-roadmap.md) · [Pump trial](../../../../Resolution/docs/reports/commits/2026-12-26-architecture-h.md)

The [contract](../../../include/orion/Exchange.h) for `R546` gives each field a single writer.
The group checks all inputs and sorts roles by unique phase.
Ports specify kind, unit, direction, time support, rule and validity.
The trial requires full coverage and zero tolerance. A consumer must integrate held power explicitly.

```mermaid
flowchart LR
    Check[Check roles] --> Stage[Copy baseline]
    Stage --> Accounts{Accounts agree?}
    Accounts -->|No| Reject[Keep baseline]
    Accounts -->|Yes| Stable{Feedback stable?}
    Stable -->|Yes| Commit[Publish once]
    Stable -->|Retry| Stage
    Stable -->|Limit| Reject
```

![Group exchange](figures/2026-12-26-architecture-h.svg)

## Publication equations

For `R547` the [coordinator](../../../src/orion/Exchange.cpp) accepts an interval $[a,b)$ only at committed time $a$.
Each exact account requires $\\sum q_{in}=\\sum q_{out}$.
Each feedback field must reproduce its previous estimate. The initial estimate is the last published value or zero.

The limit is at most 64 iterations. Only estimates carry over between iterations.
Failure retains private values, random streams, events, effects and the clock. The age is the gap to the requested end.

Legacy Play still runs registered systems in order before entity callbacks.
Scripts use value inputs and return proposals. They must keep external effects out of the trial.
The committed log represents deferred work. It provides no guarantee of external delivery.

## Verification results

[Tests](../../../tests/CoreExchangeTests.cpp) check duplicate authority, incompatible ports, invalid outputs and retry.
A rejected feedback attempt leaves the complete snapshot unchanged.
See the [verification boundary](../../../verification/TCB.md#transactional-exchange).
