# Orion and Resolution · Final architecture decision audit · 27 December 2026

## Executive Summary

**Keep closure open.** All twelve decisions have [approval for their phase scopes](2026-12-26-architecture-a.md).
Of 24 numbered acceptance tests, 23 have direct evidence at the requested fixture scale.
One has separate controls for the requested properties (`008.1`). Eleven decisions therefore have two direct results each.

The additional two-district case remains open. The reviewed schedule cuts power at 375 ms.
The 500 L result belongs to a separate control. No reviewed valve setting can make up the missing 125 ms.

[Regional measurements](../../../../Resolution/docs/reports/commits/2026-12-27-adr-closure.md) · [Prioritised roadmap](../architecture/2026-12-27-closure-roadmap.md)

Keep physics on hold. Defer expansion of long-lived regional data and external contribution intake.
Jonathan Noble retains review authority. These findings confer no new approval.

## Architecture and audit method

The baseline is `Orion-Resolution-ADRs.md` dated 26 December 2026, SHA-256 `6de217a8a121c47c578be65ed5b24c09894a75b9578e31d746b9dc1d3abe0324`.
Each row below follows the original numbering. The joint fixture at lines 23–27 has a separate verdict.
Source anchors in that proposal predate both implementations.

| Reviewed input | Revision | Contract inventory |
|---|---|---|
| Orion | `51e0537087c0088bebd0cc440de0c0b144e73c52` | [`O531–552`](../../../model/Orion.sysml) |
| Resolution | `ea309833820ef29f1440f8a5a3199b0732aaa7c2` | [`R411–429`](../../../../Resolution/model/Resolution.sysml) |
| Vanguard in both trees | `e265fb2cd6ad5988b3ef773fd94f8b63da7c6dc3` | [Orion proof limits](../../../verification/TCB.md) and [Resolution proof limits](../../../../Resolution/verification/TCB.md) |

`O540` means Orion requirement `R540`. `R414` means Resolution requirement `R414`.
**Direct** means the implemented exercise and its assertions cover the specified observation within the stated bounds.

Independent clauses can use different tests. **Split** means the required combination in one artefact remains untested.
**Open** means the requested outcome lacks a matching execution. No grade establishes global readiness.

```mermaid
flowchart TD
    D[12 approved scopes] --> A[24 numbered cases]
    A --> B[23 direct observations]
    A --> C[1 split legacy case]
    D --> E[Shared regional scenario]
    E --> F[500 L independent control]
    E --> G[300 L selected default]
    F --> H[Hold joint acceptance]
    G --> H
    C --> I[Repeat with one legacy history]
```

![Partition ownership and replay boundaries](figures/2026-12-26-architecture-i.svg)

## Original acceptance tests 001 to 006

| Case and contracts | Result | Evidence and limit |
|---|---|---|
| 001.1 · `O540` | Direct | [RigidFrames.Precision](../../../tests/CoreSpatialTests.cpp) transforms a 10 mm pair at 6,400 km through both frames and rendering. The tolerance is 0.1 mm. It describes arithmetic accuracy only. |
| 001.2 · `O540`, `R414` | Direct | `Lift` uses a moving, rotating ship and a raised lift at one instant. Two render origins differ. The inverse recovers ship position (3,5,0) m and velocity (0,2,0) m/s. `Admission` rejects cycles. [SurveyFrames.Held](../../../../Resolution/tests/RegionalSurveyTest.cpp) withholds an ambiguous height. |
| 002.1 · `O537`, `O539` | Direct | [Retirement and Retry](../../../tests/CoreIdentityTests.cpp) keep C retired after reload and creation of D. A second migration returns the same map. A stale input cannot publish. The retirement guarantee starts with durable identity. |
| 002.2 · `O538`, `R413` | Direct | `ObjectRelations` merges two local handles 42, rejects repeated identity, remaps a copied tree and retains the service key through unload, save, reload and return. [Water identity](../../../../Resolution/tests/WaterIdentityTest.cpp) checks regional keys. |
| 003.1 · `O541`, `R415` | Direct | [QuantityKinds](../../../tests/CoreSpatialTests.cpp) includes compile-time rejection of torque as energy and addition of temperature points. [GaugeBoundary](../../../../Resolution/tests/RegionalSurveyTest.cpp) covers 10 kPa above 95 kPa, 105 kPa absolute and refusal without a reference. |
| 003.2 · `O544`, `R418` | Direct | [PinnedFields](../../../tests/CoreFieldTests.cpp) retains `sample-A` after replacement during Play. It samples both cells, an uncovered point and a named assumption. [FieldCoverage](../../../../Resolution/tests/DistrictTest.cpp) checks regional support. The legacy profile still has its own pressure. |
| 004.1 · `O542–543` | Direct | [ExactSchedule and ScheduleCommit](../../../tests/CoreScheduleTests.cpp) check 60 and 100 complete intervals in 1 s, one quarter-second event, repeated order, pause, explicit steps and discarded work. |
| 004.2 · `R416–417` | Direct | [KnowledgeHistory.Demolition](../../../../Resolution/tests/HistoryTest.cpp) hides the 2017 observation for a 2020 query at the 2027 cut. It becomes visible in 2028. The 2024 change preserves the earlier interval. The schedule and history use separate fixtures. |
| 005.1 · `O545`, `R419–420` | Direct | [DistrictRebuild.Roof](../../../../Resolution/tests/DistrictTest.cpp) replaces `lidar/1` with `lidar/2`. Two products rebuild. The door and footprint retain their objects. The clean build agrees. Height 13 traces to the new input and restore recovers 11. |
| 005.2 · `R421` | Direct | `AssertionOrigins` retains simulated origin, scenario and ancestry on reimport. Two alternatives survive. A forged observation fails. Unknown coverage and confirmed absence remain distinct. This exercises the district importer. |
| 006.1 · `O546–547`, `R422` | Direct | [PumpExchange.Outage](../../../../Resolution/tests/PumpTrialTest.cpp) checks a 500 ms cut, 500 J supplied, 400 J useful, 100 J loss and zero storage change. Both stocks change by 500 L in opposite directions. This is the independent pump. |
| 006.2 · `O546–547`, `R423` | Direct | [ExchangeAdmission and ExchangeCommit](../../../tests/CoreExchangeTests.cpp) reject duplicate ownership and discard staged work. `PumpRecovery.Retry` compares [state](../../../include/orion/Exchange.h), including clock, queues, streams and deferred effects, before failure and after clean retry. This covers the effect log. Arbitrary external writes remain outside that contract. |

## Original acceptance tests 007 to 012

| Case and contracts | Result | Evidence and limit |
|---|---|---|
| 007.1 · `O548`, `R424` | Direct | [DistrictResidency.Pipe](../../../../Resolution/tests/PartitionTrialTest.cpp) retains the edge and stalls at zero time for unavailable or unknown receiver state. Restoration publishes 500 L. |
| 007.2 · `O549`, `R425` | Direct | [PartitionAuthority](../../../tests/CoreResidencyTests.cpp) and `DistrictHandover` abandon a prepared move, retry, fence the old epoch and deliver once. Expansion recovers all three residents and rejects inconsistent totals. Interruption occurs in memory. |
| 008.1 · `O536–539` | **Split** | [LegacyScene and LegacyDrafts](../../../tests/CoreLegacyTests.cpp) cover linked geometry, hierarchy, 30° lamp, Drive script, protected unknown data and allocator reuse. [Migration](../../../tests/CoreIdentityTests.cpp) tests the linked model and repeat map separately. The deleted high key belongs to a different history. No single supported linked draft demonstrates deletion, reload and repeated mapping together. |
| 008.2 · `O534–536`, `R412` | Direct | [Two editor races](../../../tests/test_authoring.py) retain the losing draft for create and same-parent saves. `PublicationOutcome` checks write, sync and rename failures, permissions, intact bytes and visible but uncertain durability. [OperatingRoot](../../../../Resolution/tests/WaterPublicationTest.cpp) covers the regional root. Assume cooperating local writers. |
| 009.1 · `O550`, `R426` | Direct | [DistrictReplay.Workers](../../../../Resolution/tests/PartitionTrialTest.cpp) reverses imports and inputs. Events, history, stocks and threshold agree for one and two [ordering workers](../../../src/orion/Replay.cpp). The [profile](../../../include/orion/Replay.h) declares zero tolerance for integer fields. This gives no floating-point or parallel solver guarantee. |
| 009.2 · `O550`, `R426` | Direct | `DistrictReplay` restores a midpoint copy. A 400 ms outage first differs at the 500 ms sample, with 400 J against 500 J. Missing generator data fails and an unsupported profile is labelled. This locates the first sampled difference. |
| 010.1 · `O551`, `R427` | Direct | [Water claims](../../../../Resolution/verification/test_water_claims.py) stale dependent claims after port changes and retain bounded history. An injected subprocess timeout blocks publication. [Orion assurance](../../../verification/test_assurance.py) rejects incompatible evidence. |
| 010.2 · `O551`, `R427–428` | Direct | [AccountComposition](../../../tests/CoreAssuranceTests.cpp) and [regional claims](../../../../Resolution/tests/WaterClaimsTest.cpp) reject an unequal interface despite two valid local accounts. The empirical regional verdict remains separate from the tested balance. |
| 011.1 · `O552`, `R429` | Direct | [BoundaryAgreement](../../../tests/CoreBoundaryTests.cpp) and [LocalReview.test_repeat](../../../../Resolution/verification/test_regional_review.py) combine route and elevation, retain the manual valve and repeat in two stores. Disputed identity and a broken crossing leave the head intact. |
| 011.2 · `R429` | Direct | `check_exports` removes public permission from levels. It holds profile, road and map. Routes and valves retain both credits and attribution. The local policy supplies identity and rights. |
| 012.1 · `O531`, `O533` | Direct | [Authoring](../../../tests/test_authoring.py) and [playback](../../../tests/HostTests.cpp) inspect and dry-run a 30° lamp. They accept 180°, reject 90°, undo, preserve the cone on intensity change, save and load in the player. |
| 012.2 · `O532`, `R411` | Direct | Independent local and Courageous builds passed. [PackageAdmission](../../../tests/DataTests.cpp) and [SurveyCapabilities](../../../../Resolution/tests/WalkTest.cpp) reject unavailable capabilities before installation and permit a registered retry. The additional process probe below observed no bundled library access. |

## Analysis of the integrated case and prior findings

The [earlier audit](2026-12-26-architecture-audit.md) identified three critical findings.
The [remediation](2026-12-26-architecture-remediation.md) now rejects missing, repeated and reversed transfer legs in `ExchangeAdmission.Legs`.
The assurance controls require matching measurements and compatible bounds. These two findings have recovery and rejection evidence within the pilot.
The third has a working valve connection. Its wider acceptance remains open.

For the [original joint run](../architecture/2026-12-26-world-roadmap.md#two-district-acceptance-run), $V=Q\Delta t=1\,\mathrm{m^3/s}\times0.5\,\mathrm{s}=0.5\,\mathrm{m^3}$.
The [study](../../../../Resolution/studies/DistrictStudy.cpp) fixes the outage at 375 ms. Even 100% gives 375 L.
The [regional measurements](../../../../Resolution/docs/reports/commits/2026-12-27-adr-closure.md) explain the four trials.

| Step | Disposition at these revisions |
|---|---|
| Identify and interpret | Two distinct keys share local handle 42. The review preserves the corrected route and manual selection. Migration, historical lookup and ordering have controls. |
| Transfer and account | Open. `entries` comes from the reference test. The reviewed default in `selected.observed` moves 300 L. Its 500 ms event is a vehicle crossing. |
| Fail and replay | Partial. Missing receiver and retry execute in the selected study. Non-convergence evidence comes from a separate control. Resume replays the prefix before taking a checkpoint. |
| Revise and publish | Partial. The clean rebuild, prior height, conflict holds and attribution pass. The selected run follows the height change. A paired run across that change with matching claims and accounts remains due. |

## Verification results and reproducibility

- Run `ctest --preset headless` with a suite filter from the verification definitions for `O531–552` and `R411–429`.
  All 48 Orion cases and 42 Resolution cases passed. The additional 13 legacy cases overlap these totals.
  The three regional design checks passed. These counts describe test execution and do not increase the 24 acceptance grades.
- In Orion, `sha256sum -c tests/legacy.sha256` passed. The authoring suite passed four cases.
  The assurance, contribution and records Python suites passed five, two and two cases respectively.
- Configure separate Ninja Release trees with `/usr/bin/g++`, unset `PYTHONPATH`, and an empty `ORION_EXTENSION` or `projects/Courageous/Courageous.cpp` by absolute path.
  The first sandbox attempt failed during compiler configuration with an unwritable compiler cache. Fresh native builds of both hosts passed.
  Neither compilation database referenced Resolution. Run `tests/test_authoring.py` with the local editor and player. Run the Courageous player with `--smoke projects/Courageous/Courageous.world`. Both passed with software rendering.
- For the extra admission probe, put a copy of the system `libm.so.6` beside a temporary version 1 document as `plugin.so`.
  Watch the copy with Linux `inotify` for opens. A deliberate read triggered the watch. Drain it before each run.
  Invoke the local player with `--smoke` on the empty scene requiring `module:resolution.chepstow/1`, then `./plugin.so`.

  Both runs exited 1 with the missing capability named. Neither opened the copy. This probe covers these two paths on Linux.
- Vanguard reported one assurance debt item in Orion and 47 in Resolution, with zero blockers.
  Preserve all proof assumptions and review dates. No new waiver, requirement, model allocation or proof claim follows from this audit.
  The checks do not establish hardware rendering, real survey accuracy, public contributor trust or planetary scale.
