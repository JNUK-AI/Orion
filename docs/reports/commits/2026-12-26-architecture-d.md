# Phase D · Persistent objects and migration

## Executive Summary

Jonathan Noble approved decision 002 and the migration part of decision 008 on 26 December 2026.
Orion keeps numeric controls and adds persistent identities to projects after explicit migration.
The original file remains available. Unsupported optional fields prevent writes.

## Architecture and scope

[Roadmap](../architecture/2026-12-26-world-roadmap.md) · [Editor instructions](../../Editor.md#project-migration) · [Water example](../../../../Resolution/docs/reports/commits/2026-12-26-architecture-d.md)

| Requirement | Existing contract | Addition |
|---|---|---|
| `R537` | `R01`, `R02`, `R13` | [Object table](../../../include/orion/Identity.h), retirement and generation checks |
| `R538` | `R68`, `R92–93` | [Logical links](../../../src/orion/Identity.cpp), independent representations and staged district import |
| `R539` | `R05–06`, `R532`, `R534–535` | [Envelope](../../../src/orion/Envelope.cpp), source digest, component schemas, migration and downgrade |

```mermaid
flowchart LR
    Source[Original file] --> Check{Supported fields?}
    Check -->|No| Protect[Keep original]
    Check -->|Yes| Map[Allocate or verify map]
    Map --> Decode[Decode at new location]
    Decode --> Compare[Compare components and links]
    Compare --> Publish[Create fresh root]
```

![Migration stages](figures/2026-12-26-architecture-d.svg)

## Allocation equation

The next handle $n$ satisfies $n > h$ for the largest issued local handle $h$ in the migrated history.
An earlier deletion in version 1 cannot contribute to this bound.
Use the first 128 bits of the digest of the namespace, source digest and original numeric key for the original assignment.
Subsequent creations use fresh random keys. The reader checks uniqueness. Keep one migrated baseline for each shared project.

The handle check compares generation, local number and persistent key. The local generation changes at load and Play.
A copied hierarchy gets new identities. Its internal logical links use the copied endpoints.

A detached district retains its identities. The host can load it again with different local numbers.
An ordinary merge rejects identity collisions. An explicit copy remaps the incoming objects and internal references.

## Verification results and recovery

The [legacy control](../../../tests/CoreLegacyTests.cpp) previously demonstrated field loss.
It now checks refusal and retention of the original bytes.
[Identity tests](../../../tests/CoreIdentityTests.cpp) check overlapping handles, a pipe loop, a transform cycle, stale references and retirement.
They check invalid envelopes, linked geometry, scripts, light and source changes.

The [process test](../../../tests/test_authoring.py) compares two conversions with the same map, independent inspections and player load.
A downgrade needs a separate path and reports the omitted data.
The [proof boundary](../../../verification/TCB.md#persistent-identity) describes the mathematical assumptions.
This phase does not migrate checkpoints or resume physics.
