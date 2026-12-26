# Phase A · Version 1 compatibility and review records

## Executive Summary

Orion now tests the version 1 reader against frozen inputs and records four migration risks.
Resolution keeps a private survey inventory and a synthetic contribution with two independent review holds.
Jonathan Noble reviews each proposed decision separately. At the close of Phase A all twelve remained pending.
Product behaviour and physics work remain unchanged.

[Architecture review](../architecture/2026-12-26-world-review.md) · [Delivery plan](../architecture/2026-12-26-world-roadmap.md)

## Architecture and ownership

```mermaid
flowchart LR
    Scene[Version 1] --> Copy[Temporary copy]
    Copy --> Drafts[Two independent drafts]
    Drafts --> Results[Compatibility observations]
    History[Eviction predicate] --> Claim[Bounded claim]
    Claim --> Review[Decision review]
    Results --> Review
```

![Control flow](figures/2026-12-26-architecture-a.svg)

Each row has a separate review outcome. The last column identifies evidence for review.
A test result cannot change a decision. Record acceptance, replacement or an implementation issue only after approval.

| Decision | Reviewer | Status | Review question |
|---|---|---|---|
| 001 | Jonathan Noble | [Phase E approved](2026-12-26-architecture-e.md) | Which frame preserves centimetre detail at the control offset? |
| 002 | Jonathan Noble | [Phase D approved](2026-12-26-architecture-d.md) | Who resolves two candidate identities after an import? |
| 003 | Jonathan Noble | [Phase E approved](2026-12-26-architecture-e.md) and [Phase G fields approved](2026-12-26-architecture-g.md) | Which quantities require a kind and frame before comparison? |
| 004 | Jonathan Noble | [Phase F approved](2026-12-26-architecture-f.md) | Can a query recover the evidence known before a correction? |
| 005 | Jonathan Noble | [Phase G approved](2026-12-26-architecture-g.md) | Can a selected pipe trace reach every source and override? |
| 006 | Jonathan Noble | [Phase H approved](2026-12-26-architecture-h.md) | Who owns a transfer after one solver rejects a step? |
| 007 | Jonathan Noble | [Phase I approved](2026-12-26-architecture-i.md) | Can a partition unload without losing the object owner? |
| 008 | Jonathan Noble | [Phase C](2026-12-26-architecture-c.md) and [Phase D migration approved](2026-12-26-architecture-d.md) | Can a stale writer replace a newer draft? |
| 009 | Jonathan Noble | [Phase I approved](2026-12-26-architecture-i.md) | Which inputs, tools and order reproduce a run? |
| 010 | Jonathan Noble | [Phase J approved](2026-12-26-architecture-j.md) | Does the evidence support each guarantee within its bounds? |
| 011 | Jonathan Noble | [Phase K approved](2026-12-26-architecture-k.md) | Can reviewers resolve identity and rights independently? |
| 012 | Jonathan Noble | [Phase B scope approved](2026-12-26-architecture-b.md) | Can the engine read the scene without regional definitions? |

## Results and compatibility

The [checksum list](../../../tests/legacy.sha256) pins an empty scene, a linked scene, its triangle and the original Courageous document.
Use the existing Courageous project tests with their own registry.
The [additional checks](../../../tests/CoreLegacyTests.cpp) extend the existing suites for `R01` and `R06`.
The primary model links and proof scopes remain unchanged.

| Control | Observed result | Treatment |
|---|---|---|
| Empty and linked scenes | Empty load succeeds. Child 2 retains parent 1, three vertices and a relative mesh source. | Preserve. Resolve the mesh beside the temporary scene. |
| Drive | Missing registration prevents loading. Registration restores speed 19. | Preserve registry keys and parameters. |
| Light | 30 degrees survives. A rejected 90 degree save leaves the destination readable. | Preserve validation and failure isolation. |
| Erase entity 3 | The next identifier is 4 in memory and 3 after reload. | Record reuse for D. The deletion occurs before the save. |
| Two writers | The second name survives. The first addition disappears. Two entities remain. | Revisit in C. This checks sequential saves only. |
| Unknown field | The reader accepts `futureField`. The writer omits it. | Revisit in D before migration. |
| Global position | A 0.01 m displacement disappears at 6400000 m. | Revisit in E. This does not measure survey accuracy. |

Keep the original inputs when an approved change removes a risk. Update the relevant assertion and attach the earlier observation to the migration test.
Write only to fresh scratch directories.

## Claim equation and evidence

For one changed commit with initial depth $0 \\le d \\le 64$, the expected depth is $d' = \\min(d + 1, 64)$.
The [history claim](../../../verification/history.json) cites the [bounded harness](../../../verification/bmc/History.cpp) for `R02`.
It checks the production eviction predicate. The runtime control commits 72 changes, undoes 64 and leaves eight entities.
The harness cannot prove snapshot contents or the behaviour of a complete session.

The Resolution water claim uses a runtime observation for `R102`. It checks retention after a rejected dispatch.
Neither result proves the other. Neither establishes a combined system guarantee.

## Proposed record format

The [offline checks](../../../verification/records.py) define the three closed examples.
Dates use an inclusive start and exclusive end. All lists contain distinct strings.
Each record carries its own schema version. Reject missing, extra or duplicate fields.

- `mapping/1` scopes the source feature to a project namespace. It separates the candidate object from its representation and records predecessor identifiers.
  A disputed match retains competing candidates. A predecessor cannot point to the same object.
- `claim/1` binds a guarantee to one project, requirement, revision, method, scope, bounds, premises, dependencies, result and evidence marker.
  [This invalid claim](../../../verification/invalid-claim.json) omits the premises.
- `contribution/1` binds the parent digest, contributor, region, interval, sources, rights, changes, overrides and affected claims.
  Resolution owns the synthetic packet and both invalid regional examples.

Compute the packet digest with `SHA-256` over the sorted compact output of Python `json.dumps`.
Use its default character escaping and encode as `UTF-8`. Omit only the contribution digest field.

This detects changes against the stored digest. It gives no authority to a contributor.
The checker resolves local evidence markers. It cannot authenticate the revision or establish that a proof passed.

## Reproduction

```sh
sha256sum -c tests/legacy.sha256
ctest --preset headless -R '^(Design.ArchitectureRecords|Persistence.Legacy.*|Hierarchy.LegacyPrecision|Edits.HistoryHasFiniteDepth)$'
cmake --build --preset dev --target verify_all
```

Run the Resolution controls from that project. Keep Phase B and the physics programme on hold.

## Verification observations

Vanguard verified 338 existing requirements. The core suite now contains 456 tests.
The standards scan found no violations in 379 Python and 229 C++ files. It used no exemptions.

The separate `clang-tidy` check passed for the new test file.
For `DataTests.cpp` the same check reported 153 diagnostics before fixture extraction and 144 afterwards.
The remaining diagnostics also occur in the baseline. They include literal style and direct header use.
