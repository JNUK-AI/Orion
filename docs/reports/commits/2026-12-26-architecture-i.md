# Phase I · Ownership and reproducible restart

## Executive Summary

Jonathan Noble approved decisions 007 and 009 for Phase I on 26 December 2026.
The regional index separates missing coverage from confirmed absence.
A vehicle can change owner without losing a queued event. The replay trial orders inputs independently of the worker count.

## Architecture and scope

[Roadmap](../architecture/2026-12-26-world-roadmap.md) · [District trial](../../../../Resolution/docs/reports/commits/2026-12-26-architecture-i.md)

For `R548` the [regional index](../../../include/orion/Residency.h) binds each cursor to a region, representation, coverage and revision.
Storage failure has a separate status. A known unloaded object retains its key.
The [editor](../../../src/orion/control/Tools.cpp) still uses the complete local page and compact handle order.
A visibility change cannot transfer authority.

```mermaid
flowchart LR
    Owner[Owner and queue] --> Stage[Prepare copy]
    Stage --> Check{Revision and events match?}
    Check -->|No| Retain[Retain owner]
    Check -->|Yes| Commit[Change owner and epoch]
```

![Handover](figures/2026-12-26-architecture-i.svg)

## Transfer equation

For `R549` the [coordinator](../../../src/orion/Residency.cpp) applies $e'=e+1$ only on commit.
It rejects transfers past an earlier pending event. The new owner can deliver an event at the transfer boundary.
A read copy specifies a revision and a half-open validity interval in milliseconds.

## Execution profiles

Legacy Play profile 1 runs systems in registration order. It then binds visible entities in compact handle order.
Each entity runs its slots in dispatch order. This historical order has no general restart guarantee.

For `R550` the [trial profile](../../../src/orion/Replay.cpp) orders inputs by time, phase, system, subject and sequence.
One worker sorts the batch. Two workers sort separate ranges and merge them. The exchange remains serial.
Each stream uses the standard seed sequence over length-prefixed scenario, process and object keys.
The default exchange retains phase seeds for callers without a stream declaration.

## Verification results

[Tests](../../../tests/CoreResidencyTests.cpp) exercise partial enumeration, stale proposals, delayed writers and replay ordering.
The water and regional event types share one compilation test.
The [verification boundary](../../../verification/TCB.md#partition-ownership-and-replay) limits the claim to the declared profiles.
