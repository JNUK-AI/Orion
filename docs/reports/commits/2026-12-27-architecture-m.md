# Phase M · Recover one simulation revision

## Executive Summary

Orion can now open a schedule at a saved tick.
The exchange checks the first transfer before it accepts the stored state.
The local journal keeps the previous revision and checks the new record before commit.
The [district trial](../../../../Resolution/docs/reports/commits/2026-12-27-architecture-m.md) uses these controls.
Physics remains on hold.

## Architecture and ownership

The [model](../../../model/Orion.sysml) assigns the controls to `R543`, `R547` and `R550`.
The host selects the plan and the input identities.
The [schedule](../../../src/orion/Schedule.cpp) checks the time.
The [exchange](../../../src/orion/Exchange.cpp) checks the accounts, events and random streams.
The [journal](../../../verification/checkpoints.py) checks the parent and each effect identifier.

```mermaid
flowchart LR
    Host --> Schedule --> Exchange --> Candidate
    Candidate --> Journal --> Revision
    Revision --> Host
```

![Execution and replay](figures/2026-12-26-architecture-i.svg)

## Equation and scope

At frequency $f$ in hertz, tick $n$ occurs at $t=n/f$ seconds.
The district trial saves tick 30 at 60 Hz.
The host can restore this first boundary directly.
The journal uses a local SQLite transaction.
It detects damage to a record. It cannot repair damage to the database file.

## Verification results

The first tests exposed missing controls for the saved position and exchange state.
The focused schedule and exchange tests then passed.
They cover 12 000 ticks, retry and changes to stored values.

The performance check expected 502 tests and rejected the new count.
The core executable passed all 504 tests.
The unit and performance checks now require 504 tests.
The [proof boundary](../../../verification/TCB.md) separates the parent check from the process tests.
The ledger covers logical effects in the database.
External delivery and distributed consensus remain outside this trial.
