# Phase C · Local publication

## Executive Summary

Jonathan Noble approved decision 008 on 26 December 2026 for the local publication work in Phase C.
Two editors can open one project. Only one can save against the same parent. The other retains its edits.
Migration, distributed storage and physics remain outside this approval.

## Architecture and contract

[Delivery plan](../architecture/2026-12-26-world-roadmap.md) · [Requirements](../../../ARCHITECTURE.md#local-publication) · [Resolution package](../../../../Resolution/docs/reports/commits/2026-12-26-architecture-c.md)

| Caller | Retained | Phase C change |
|---|---|---|
| [Project](../../../src/orion/Project.cpp) | `R02`, `R05`, `R06`, `R532` | `R534` binds the decoder input to the open file. History restores the saved parent. |
| [Editor](../../../editor/Editor.cpp) and [model control](../../../src/orion/control/Tools.cpp) | `R13`, launch path and clean point | `R535` distinguishes conflict, failure and uncertainty. Mark the draft clean only on success. |
| [Generation](../../../src/orion/GenerationFile.cpp) | `R96` candidate validation | `R536` advances the file parent only after successful load or publication. |

```mermaid
flowchart LR
    Lock[Lock directory] --> Check{Same parent or fresh name?}
    Check -->|No| Conflict[Keep draft]
    Check -->|Yes| Stage[Write and synchronise]
    Stage --> CheckAgain[Check parent again]
    CheckAgain --> Rename[Atomic rename]
    Rename --> Barrier{Directory synchronised?}
    Barrier -->|Yes| Saved[Advance parent]
    Barrier -->|No| Inspect[Inspect and report uncertainty]
```

![Writer protocol](figures/2026-12-26-architecture-c.svg)

## Parent equation and recovery

For observed parent $p$ and current entry $h$, replacement requires $p=h$ under the directory lock.
The [writer](../../../src/orion/Publication.cpp) compares the canonical parent path, leaf, device, inode and complete bytes.
An open file pins the inode even after replacement. Each retained revision costs one handle and its input bytes.

A hard link with another name remains an independent entry. An alias of the directory shares its lock.

A fresh path uses `RENAME_NOREPLACE`. New files use mode `0600`.
Replacement preserves ordinary permissions, owner and group. Reject unsupported access lists, special modes and changes of owner.

Use a local store with stable directories, ordinary access modes and cooperating writers.
The second comparison can detect an external edit. An external process can still write between comparison and rename.

Before rename, an error preserves the original root. After rename, a failed directory barrier leaves durability uncertain.
Inspect the installed bytes. Keep the draft and its original parent until recovery.
See [editor recovery](../../Editor.md#local-saves-and-conflicts) and [control recovery](../../ModelControl.md#local-publication).

## Verification results

The initial controls reproduced lost updates in both writers and loss of group read access.
The [file tests](../../../tests/CoreLegacyTests.cpp) inject write, file barrier, rename and directory barrier failures.
The [generation test](../../../tests/GenerationTests.cpp) checks retained readers and reload.
The [process test](../../../tests/test_authoring.py) races two creators and then two editors through a directory alias.
Each race produced one winner and an inspectable losing draft.
The [proof boundary](../../../verification/TCB.md#local-publication) excludes power loss and uncooperative writers.
