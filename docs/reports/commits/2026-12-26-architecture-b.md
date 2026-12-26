# Phase B · Light authoring and project admission

## Executive Summary

Orion now uses a shared light cone descriptor from the editor through project storage and playback.
Existing control clients keep their original light response. Projects can declare required capabilities.
An unavailable provider stops loading before the first entity and protects the existing file.

## Architecture decision 012

Jonathan Noble approved the Phase B subset on 26 December 2026. The other eleven decisions remain pending.
The approval covers the light pilot and installed module boundary described in the [roadmap](../architecture/2026-12-26-world-roadmap.md).
It does not authorise automatic extension discovery, regional rule promotion, Phase C or additional physics.

| Scope | Existing contracts retained | Additional contract |
|---|---|---|
| Registry and storage | `R03`, `R06` | `R532` checks installed keys before asset resolution and protects existing declarations. |
| Editing and inspection | `R09`, `R12–15` | `R531` adds partial cone updates and opt-in inspection to the same transaction. |
| Playback | `R10` | `R533` tests the actual player with a saved cone and an invalid endpoint. |
| Regional installation | Resolution `R02`, `R13`, `R334` | [Resolution `R411`](../../../../Resolution/docs/reports/commits/2026-12-26-architecture-b.md) supplies the Chepstow contract. |

```mermaid
flowchart LR
    File[Version 1 input] --> Check{Installed keys}
    Check -->|Missing| Stop[Read only]
    Check -->|Present| Draft[Candidate]
    Draft --> Rule[Light cone]
    Editor[Inspector] --> Rule
    Control[Model edit] --> Rule
    Rule --> Save[Validated world]
    Save --> Player[Player]
```

![Shared cone validation](figures/2026-12-26-architecture-b.svg)

## Domain equation

For half angle $a$ in degrees, the rule is $1 \le a < 90 \lor a = 180$.
The [descriptor](../../../include/orion/World.h) supplies the version, key, endpoints, default and validator.
The numeric input and its stored representation must both satisfy the domain.

The local axis is negative Z. The authored value persists through undo, preview copies and save.
The running preview exposes a read-only value. No runtime state enters the document through this field.

## Verification results and recovery

Before the change the package test accepted an unknown module. The control test rejected the new inspection argument.
The original player already handled the file endpoints.
The [host check](../../../tests/test_authoring.py) uses two real editor sessions, one player and disposable documents.
It exercises legacy and negotiated inspection, dry run, edit, undo, intensity change, rejection and save.
The unavailable module control verifies the diagnostic and unchanged bytes before any save.

Use the [editor instructions](../../Editor.md) and [control examples](../../ModelControl.md) to reproduce the behaviour.
An unsupported document stays closed for editing. A failed interactive open leaves the previous session intact.
The header check cannot detect a concurrent replacement after inspection. Writer coordination remains outside this phase.
