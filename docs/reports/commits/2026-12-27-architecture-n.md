# Phase N · Hold a service transfer during unloading

## Executive Summary

A service can leave memory between preparation and transfer.
The owner must retain the event queue during this interval.
Orion now checks the selected region and the destination before transfer.
The caller can restore the original owner and retry with a current inventory.
The [private survey rehearsal](../../../../Resolution/docs/reports/commits/2026-12-27-architecture-n.md) uses this operation.
Physics remains on hold.

## Architecture and ownership

The [model](../../../model/Orion.sysml) assigns the service rule to `R549`.
The [authority](../../../src/orion/Residency.cpp) checks the scope, service key and residence.
It then checks the epoch, revision and event queue.
The caller owns the service selection and the inventory for the call.

```mermaid
flowchart LR
    Prepare --> Lookup
    Lookup -->|Unloaded| Hold
    Hold --> Lookup
    Lookup -->|Resident| Validate
    Validate --> Commit
```

![Ownership and replay](figures/2026-12-26-architecture-i.svg)

## Equation and scope

For epoch $e$, the next epoch is $e+1$ only on success.
A rejected attempt retains $e$ and all pending events.
The [proof](../../../verification/smt/R549.py) assumes one coordinator and a stable inventory.
It does not model remote delivery.

## Verification results

The original transfer accepted an unloaded destination.
The [service test](../../../tests/CoreResidencyTests.cpp) now checks rejection, recovery and one delivery.
All 13 focused tests passed.
The core inventory increases from 504 to 505 tests.
The unit and performance checks require the new total.
