# Phase L · Combined migration history and decision register

## Executive Summary

The [combined fixture](../../../tests/CoreIdentityTests.cpp) closes the missing test combination for decision 008.1.
It reproduces the version 1 allocation limit and protects extended documents.
Orion keeps the same reader, allocator and migration code.
The [decision register](../../adr/README.md) records the approved phase scopes.
[Resolution](../../../../Resolution/docs/reports/commits/2026-12-27-architecture-l.md) owns the separate regional case. Physics remains on hold.

## Architecture and ownership

The [model](../../../model/Orion.sysml) makes the recorded key boundary explicit for `R539`.
The new history uses the existing `R534–538` publication and identity controls.
Only temporary directories receive migrated files.

```mermaid
flowchart LR
    A[Linked parent and child] --> B[Delete highest key]
    B --> C[Version 1]
    C --> D[First migration]
    D --> E[Repeat with retained map]
    C --> F[Extended copy]
    F --> G[Reject and preserve bytes]
```

![Migration and identity checks](figures/2026-12-26-architecture-d.svg)

## Analysis of the retained map

For recorded keys $K=\{1,2\}$ the migration map must have $|K|=2$ entries.
The draft deletes key 3 before saving. The missing entry carries no permanent identity.
The initial comparison of next allocations failed with 3 after reload and 4 in memory.
The regression checks each expected result separately. Reconstructing an unseen retirement would invent history.

The [proof boundary](../../../verification/TCB.md) retains the existing map validity premise.
The test checks that premise on one linked scene. No model claim covers all file contents.

## Verification results

Nine focused tests passed with `core_tests --gtest_filter=ProjectMigration.*:Persistence.Legacy*:ObjectRelations.*:PersistentObjects.*`.
The linked test compares the parent, script, 30° light, hierarchy, mesh source and triangle after both migrations.
It checks equal identity tables, the original bytes and the exact reason for refusing the extended copy.
A failed migration leaves no destination.

The [crosswalk](../../plans/2026-12-26-world-physics/architecture-crosswalk.csv) retains 270 assignments.
Only the live entries for seven Resolution amendments changed.
The [supplement](../../plans/2026-12-26-world-physics/ARCHITECTURE.md) uses the current source layout.
The locked plan, phase sheets and approvals remain unchanged.
Review the [next recovery work](../architecture/2026-12-27-closure-roadmap.md) separately.
