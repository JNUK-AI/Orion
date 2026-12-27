# Can a reviewed world revision drive a reproducible simulation?

## Executive Summary

[Subsequent remediation and verification](2026-12-26-architecture-remediation.md) · This audit records the original failures. Physics remains on hold.

**Keep physics on hold. Keep external contributions closed.** All twelve decisions have working controls within the approved scopes of phases A to K. The two districts do not yet run a simulation derived from the revision that the reviewer selected. Two negative tests also exposed gaps in transfer accounting and claim review. Resolve these before reconsidering phase 003.

This audit covers Orion `afdb368a904a` and Resolution `c8be15b0ec1e` on 26 December 2026. Jonathan Noble retains review authority. The [decision register](2026-12-26-architecture-a.md) and [roadmap](../architecture/2026-12-26-world-roadmap.md) define the approved scope. These findings confer no further approval.

[Regional evidence](../../../../Resolution/docs/reports/commits/2026-12-26-architecture-audit.md) · [Physics dependencies](../../plans/2026-12-26-world-physics/ARCHITECTURE.md) · [All 270 assignments](../../plans/2026-12-26-world-physics/architecture-crosswalk.csv)

## Architecture and audit method

I compared the two acceptance groups for each decision in `Orion-Resolution-ADRs.md` with the contracts, source paths, tests and generated evidence. The [original review](../architecture/2026-12-26-world-review.md) records the earlier state. The current [Orion model](../../../model/Orion.sysml) adds 22 contracts from `R531` to `R552`. The [Resolution model](../../../../Resolution/model/Resolution.sysml) adds 19 from `R411` to `R429`. The prefixes `O` and `R` below identify the repositories in that order.

```mermaid
flowchart LR
    Input[Two contributions] --> Review[Regional selection]
    Review --> Products[Local products and rights]
    Fixture[Fixed pump inputs] --> Trial[Exchange and replay]
    Trial --> Keys[Endpoint keys for review]
    Keys --> Review
    Review -. Required binding .-> Run[Run selected revision]
    Run -. Required evidence .-> Claims[Claims for this run]
    Scene[Chepstow document] --> Host[Current host updates]
```

![Existing claim review process](figures/2026-12-26-architecture-j.svg)

Each row identifies evidence for both acceptance groups. A fixture demonstrates the listed case. The final column gives the limit of that evidence and a test for wider use. A gap outside the approved pilot does not invalidate its result.

## Acceptance evidence for decisions 001 to 006

| Decision and contracts | First acceptance group | Second acceptance group | Remaining work and exit test |
|---|---|---|---|
| 001 · `O.R540`, `R.R414` | [RigidFrames.Precision](../../../tests/CoreSpatialTests.cpp) checks 10 mm separation near a 6,400 km origin with error below 0.1 mm. | `Lift` checks moving frames, rotation, velocity and two render origins. `Admission` and [regional survey](../../../../Resolution/RegionalSurvey.cpp) reject cycles and ambiguous heights. | The render calculation and one survey tile bound the result. Move a live camera between tiles and compare motion, datum and uncertainty at the join. Keep survey accuracy separate from arithmetic error. |
| 002 · `O.R537–539`, `R.R413` | [PersistentObjects.Retirement and ProjectMigration.Retry](../../../tests/CoreIdentityTests.cpp) exercise retirement across reload and repeatable mapping. | `ObjectRelations` separates equal local handles, copies internal links, retains an unloaded endpoint and rejects a collision. [Water identity](../../../../Resolution/WaterIdentity.cpp) exercises a source key. | Chepstow still opens version 1. Reimport a split and a merge on a copy. Resolve every retained relation, tombstone and disputed match before switching roots. |
| 003 · `O.R319–328`, `O.R541`, `O.R544`, `R.R415`, `R.R418` | [Kinds](../../../include/orion/Measure.h) exclude torque as energy and addition of two temperature points. `QuantityKinds.Reference` converts 10 kPa gauge at 95 kPa to 105 kPa absolute and rejects a missing reference. | [PinnedFields](../../../tests/CoreFieldTests.cpp) tests provider replacement, boundary samples, fallback and provenance. [Resolution](../../../../Resolution/RegionalFields.cpp) supplies pressure cells. | A profile value and a field sample can travel by separate paths. Give all consumers the same selection. Test a changed registry, a vector in a moving frame and a missing sample at restart. |
| 004 · `O.R542–543`, `R.R416–417` | [ExactSchedule and ScheduleCommit](../../../tests/CoreScheduleTests.cpp) cover 60 and 100 intervals, an event at 1/4 s, order, pause, step and rollback. | [History](../../../../Resolution/HistoryTest.cpp) separates the 2017 survey, 2020 query, 2027 cut and 2028 ingestion. The 2024 demolition preserves earlier queries. | The schedule and history are separate fixtures. Pin both cuts, branch and event order in a saved run. Replay through a correction without changing the original answer. |
| 005 · `O.R545`, `R.R419–421` | [DistrictRebuild](../../../../Resolution/DistrictTest.cpp) checks roof replacement, footprint and manual door retention, explanation and agreement with a clean build. | The district retains prediction ancestry, conflicting evidence, absence and missing coverage. [EvidenceLinks](../../../tests/CoreFieldTests.cpp) checks references. | Trace one live player value through the selected assertion, processing versions and permissions. Change a source and compare affected outputs and retained overrides with a clean build. |
| 006 · `O.R546–547`, `R.R422–423` | [Pump trial](../../../../Resolution/PumpTrialTest.cpp) splits at 500 ms. Input is 500 J, useful work 400 J, loss 100 J and storage change 0 J. Both endpoints report 500 L transferred. | [Exchange tests](../../../tests/CoreExchangeTests.cpp) and the pump cover a second writer, missing input, failed iteration, discarded work and clean retry. | [Exchange](../../../src/orion/Exchange.cpp) checks the equations that a caller supplies. Require full coverage of conserved transfers and enforce the participant side effect contract. See finding 1. |

## Acceptance evidence for decisions 007 to 012

| Decision and contracts | First acceptance group | Second acceptance group | Remaining work and exit test |
|---|---|---|---|
| 007 · `O.R548–549`, `R.R424–425` | [Partition trial](../../../../Resolution/PartitionTrialTest.cpp) keeps the pipe when its endpoint leaves memory and stalls on missing input. | [PartitionAuthority](../../../tests/CoreResidencyTests.cpp) and the trial exercise interruption, retry, one arrival, an old writer and population totals. | The example has a known distribution. Kill a writer during handover, recover from durable state and reject a delayed message. Compare inventories, event identity and declared approximation error after expansion. |
| 008 · `O.R534–539`, `R.R412` | [Legacy cases](../../../tests/CoreLegacyTests.cpp) and migration tests cover hierarchy, linked geometry, cone, scripts, the lost allocator history and unknown data. Reject an unsafe rewrite. | [Authoring races](../../../tests/test_authoring.py) and [publication](../../../src/orion/Publication.cpp) cover competing creates and saves, losing drafts, failures around rename, permissions and uncertain durability. | The guarantees depend on cooperating writers and filesystem support. Exercise a versioned run checkpoint on disk. Fail each write and reopen in a fresh process. Distinguish a document save, regional approval and simulation commit. |
| 009 · `O.R550`, `R.R426` | [Replay](../../../src/orion/Replay.cpp) and [pump](../../../../Resolution/PumpReplay.cpp) compare repeated and reversed inputs, one and two workers, event order, bounds and a threshold. Worker variation covers ordering. | Midpoint recovery, changed outage, missing generator and unsupported profiles have controls. The 400 ms cut first differs at the 500 ms sample. | That sample bounds detection time. It cannot locate the causal instruction. Reload all solver state from disk, vary actual worker execution and report the earliest divergent event and bracket for continuous values. |
| 010 · `O.R551`, `R.R427–428` | [Review](../../../verification/assurance.py) propagates changed port and interval dependencies. It retains unrelated history and reports a timeout as unknown. | [Accounts](../../../include/orion/Assurance.h) reject unequal transfers despite local balance. [Water claims](../../../../Resolution/verification/water_claims.py) separate fit from balance. | Metadata agreement can connect different measurements. Require the same observable and applicable bound. See finding 2. |
| 011 · `O.R552`, `R.R429` | [Regional review](../../../../Resolution/verification/test_regional_review.py) repeats a local merge, retains an override and checks identity, route failures, stale parents and rollback. | [Contribution validation](../../../verification/contribution.py) and regional rights closure hold dependent outputs and keep cleared outputs with attribution. | The host supplies identity and rights. Bind the accepted root to actual solver inputs, resolve every required review and test neighbour topology and rights withdrawal. See the regional report. |
| 012 · `O.R531–533`, `R.R411` | [Authoring](../../../tests/test_authoring.py) and the light controls preserve 30 degrees through inspection, edit, undo and reload. The checks accept 180, reject 90 and retain the cone after an intensity edit. | Standalone and Courageous controls exercise independent loading. `SurveyCapabilities` rejects missing modules before mutation. Installed code supplies the capabilities. | Repeat a clean isolated build for each supported host at release. Check that each new extension round trips through file, inspector, automation and player. Keep regional keys outside the core. |

## Equation and negative controls

### Finding 1 · A missing equation permits an incomplete transfer

For a closed pipe require $r=\Delta V_s+\Delta V_d=0$. With a boundary or material in transit, include the signed boundary and storage terms. A valid local equation alone cannot establish coverage.

Create a fresh `Chepstow::pumpTrial()` for each row. Construct `Orion::Exchange` after each plan edit. Call `advance(0,1000,scripts)` once and inspect `state()`. Values are in microlitres.

| Plan | Scripts | Revision | Source | Receiver |
|---|---|---:|---:|---:|
| Original | `inconsistentReceiver()` | 0 | 1000000000 | 0 |
| Remove the last volume balance with `balances.pop_back()` | `inconsistentReceiver()` | 1 | 500000000 | 0 |
| Append a copy of the final balance | Default | 1 | 500000000 | 500000000 |

The second case published with 500 L missing. The third admitted a duplicate equation without a second debit. These are disposable configurations. The normal pump rejected the inconsistent receiver. There is no evidence of lost Chepstow water.

Declare each conserved stock, transfer identity, unit, orientation, interval and boundary. Require each expected leg once per account. Permit independent laws to share a measurement. Reject missing or repeated legs before publication. Prove that failure retains clock, queues, streams and effects, then compare retry with a clean run.

### Finding 2 · A numerical premise can refer to another observable

Run this control from Orion with `PYTHONPATH=verification python3 -B`. It changes only the records in memory.

```python
import assurance as a
b = a.history()
p = b | dict(kind="mathematical", arithmetic="real", floating_claim=True,
             result="proved", guarantee="Floating error in energy below one joule")
s = b | dict(kind="numerical", arithmetic="floating", result="tested",
             guarantee="Temperature error below one kelvin")
print(a.review({"target": p}, a.current_history())["target"])
p = p | dict(assumptions=[a.link("sample", s)])
print(a.review({"target": p, "sample": s}, a.current_history())["target"])
```

The first verdict was `unknown`. The second was `proved`. The metadata matched while the guarantees described different quantities. This exposes a limit of claim composition. It does not overturn an individual solver proof.

Require a typed target, unit, domain, norm, tolerance, method and independently verifiable result reference. Reject unrelated, relabelled or weaker bounds. Retain a positive control with the exact measurement. Invalidate dependent claims when the run or measurement changes.

## Priorities and decision points

| Order | Owner and scope | Evidence for the next decision |
|---|---|---|
| Critical · 1 | Orion with Resolution pump controls, decisions 006 and 010 | Turn both findings into failing regressions. Require admission, rollback, positive retry and independent evidence checks above. |
| Critical · 2 | Orion execution and persistence, Resolution integration harness, decisions 002 to 009 | Demonstrate one exact clock and atomic revision with a pinned regional input. Interrupt at an off-grid event, unload, restart and compare with uninterrupted execution. Include a stale owner and a rejected write. |
| Critical · 3 | Both maintainers and Jonathan Noble | Review unresolved assumptions, compatibility and the [phase 003 entry tests](../../plans/2026-12-26-world-physics/ARCHITECTURE.md). Require a separate restart decision. Keep the pilot isolated from live Chepstow. |
| High · 4 | Resolution with Orion identity, field and storage services | Before regional expansion, migrate a copy and trace an approved edit through a real import, independent rebuild, save and player query. Recover the preceding selection. Test cross-tile precision and multirate replay. |
| High · 5 | Resolution contributor review and Orion boundary checks | Before external intake, verify trusted identity, permissions, hostile input limits, review receipts, topology, licence withdrawal and reproducible export. Obtain separate maintainer approval. |
| Release · 6 | Both release owners | Measure growth, memory, latency, interruption recovery and numerical drift over larger representative workloads. Set budgets before measurement. Repeat isolated build, real survey and hardware controls. |

These priorities are audit recommendations. No phase beyond K has started. The [verification boundary](../../../verification/TCB.md) limits the formal claims.

## Verification results

The focused Orion run passed 83 cases. A separate selection of legacy, simulation, water worker and standalone cases passed 21. The four process tests in `python3 -B tests/test_authoring.py build/dev/editor build/dev/player` passed. All four entries in `sha256sum -c tests/legacy.sha256` matched. The existing Courageous build ran its smoke check with software rendering.

Use `ctest --preset headless` with the suite names above and the `Design` group for the decision controls. Run `cmake --build --preset dev --target verify_all` and the design and formal checks for model coverage. The focused runs do not constitute a fresh complete behavioural, hardware or endurance campaign. This audit changes documentation only.
