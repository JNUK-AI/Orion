# Remaining architecture work · 27 December 2026

## Decision requested after the audit

**Start with the exact reviewed two-district case and the combined legacy history when authorised.**
Both can use isolated data. Neither requires a physics implementation, a new storage platform or conversion of Chepstow.
The [joint audit](../commits/2026-12-27-adr-closure.md) and [regional measurements](../../../../Resolution/docs/reports/commits/2026-12-27-adr-closure.md) give the baseline.
This roadmap proposes work. Jonathan Noble reviews each exit. Keep physics on hold across every phase.

The [original roadmap](2026-12-26-world-roadmap.md) covers phases A to K. The letters below continue that sequence.
Priority follows the decisions at risk. A false acceptance blocks all downstream work. Data loss blocks migration.
Loss of authority, rights or reproducibility blocks shared publication.

| Priority and phase | Responsible team | Requires | Decision enabled by a pass |
|---|---|---|---|
| `P0` · L · Original acceptance | Resolution study and Orion persistence | Reviewed baselines | Reassess 008.1 and the joint fixture |
| `P0` · M · Atomic recovery | Orion execution and Resolution study | L regional case | Review coupled execution and recovery on a private copy |
| `P1` · N · Regional migration | Resolution survey and Orion storage | L legacy case, M before release of a copy | Consider a versioned private baseline |
| `P1` · O · Collaboration | Resolution review and Orion package admission | M and N | Consider a closed contributor pilot |
| `P2` · P · Operating limits | Both host teams | M, N and O | Set supported workloads and review expansion |

## L · Close the original evidence gaps

Run the following independent tasks in parallel. Retain all existing controls.

1. **`L1` · One reviewed run.** Resolution owns `R422–429`. Orion supplies `R542–543` and `R546–552`.
   Start with two local handles 42 and distinct keys. Approve the route, initial elevation and a manual 100% valve.
   Bind the schedule, controller, generator, authority epochs, input versions and solver identity to the reviewed revision.

   Use a named 500 ms outage profile alongside the current 375 ms profile. Only a host-approved profile can select a schedule.
   First demonstrate that the present study cannot reach 500 L. Then require 1 m³/s for 0.5 s and zero thereafter.

   At 1 s both stores must contain 500,000,000 µL. Require one outage and one transfer. Disambiguate simultaneous crossing and outage by phase.
   Check 500 J supplied, 400 J useful, 100 J loss, zero storage change and zero residual in both stores, the interface and the energy account.
2. **`L2` · Fail and replay the same run.** Remove the downstream partition without a substitute. Separately force failed convergence after staging.
   Compare the entire last committed state, clock, queues, streams, ownership and effects. Reject publication on failure.
   Recover and compare with a clean run, reversed input order and both supported ordering worker counts.

   Change only elevation. Compare affected products with a clean build, flag the manual selection, retain the earlier query and verify claim invalidation.
   Repeat from an empty store. Save a manifest per execution with the parent, result, conflicts, permissions, trace, accounts, residuals, effects and verdicts.

   Use the same execution identity for every dependent record. Substitute the valid 375 ms accounts into the 500 ms bundle and require rejection.
   Alter the opening alone and check the first changed field. Keep independent reference calculations.
3. **`L3` · One legacy history.** Orion owns `R534–539`. Build a supported version 1 hierarchy with linked mesh, 30° lamp and Drive parameters.
   Create and delete the highest key before save. Compare the next allocation in the live draft and reopened file.
   Version 1 loses that history. Record the limitation. Never infer a retired persistent identity from an absent key.

   Migrate twice with one map into fresh directories. Compare identities, hierarchy, resolved mesh, angle and script values.
   Test a sibling copy containing an unknown field. Reject unsafe migration or rewrite, preserve its bytes and leave no output on failure.
4. **`L4` · Make the review durable.** Index each [phase approval](../commits/2026-12-26-architecture-a.md), its scope, date, reviewer, implementation issues and test evidence.
   Reconcile the proposed canonical Orion `docs/adr/` directory and Resolution revision pin with the maintainer.
   Retain a digest of the original proposal. Link later decisions that replace a contract. Do not infer approval of broader scope.
   Repair the seven stale Resolution file references listed below in the current supplement and regenerate the live crosswalk. Preserve the locked plan.

**Exit.** Review the combined migration history and a matched, repeatable bundle for every step of the [regional procedure](2026-12-26-world-roadmap.md#two-district-acceptance-run).
An unrelated passing test cannot supply a missing account. Keep both input worlds intact on failure.

## M · Commit one recoverable simulation state

- **`M1` · Time and input ownership, 003–006.** Admit an exact common scale or rational instants. A 60 Hz tick lasts 50/3 ms.
  Test 100 Hz, 1/7 s, a split between ticks, coincident events, overflow, long duration, pause, step and retry.
  Freeze the scenario, valid and knowledge cuts, provider versions and owner epochs. Resolve profile and field precedence once.
  Reject absent coverage before advancing. Repeat a query after a later correction and preserve the saved answer.
- **`M2` · Transaction and recovery, 006–010.** Stage solver history, transfers in flight, queues, random states, ownership and effects together.
  Isolate callbacks from shared writes. Keep diagnostics outside the discarded state. Persist a versioned checkpoint with input position and a durable effect identifier.

  Stop the writer before and after installation and during handover. Restart in another process with prefix execution disabled.
  Restore the midpoint directly. Require one owner, one arrival, one effect and rejection of old writes. Reject corrupt state and report the last complete revision.
- **`M3` · Evidence, 009–010.** Invalidate claims on changes to a bound, measurement, event, generator or integration interval.
  Retain independent history results. Test timeout, unknown results, wrong units and a locally balanced interface mismatch.
  Require a valid witness, feasible negative mutation and rejection for each changed proof. Keep empirical accuracy distinct from conservation.

**Exit.** Compare every boundary with uninterrupted execution. Require exact discrete order and the declared numerical limits.
Retain the previous checkpoint until the new one passes recovery. This gate permits a separate review of the physics prerequisites only.

## N · Migrate a private Chepstow copy

Resolution owns source selection, rights, datum and regional controls. Orion owns reusable identity, frame and publication rules.

- **001–002 and 008.** Inventory the version 1 world and dependencies. Migrate a copy twice. Reimport a split and a merge.
  Inspect unresolved matches, deleted keys, cross-tile services and stale writers. Require complete reference resolution or a review hold.
  Exercise concurrent edits, permission loss and interrupted publication. Restore the original manifest and verify its checksums.
- **001 and 003–005.** Move a camera and a moving observer across a real tile boundary. Compare positions and velocities against independent controls.
  Record vertical datum, uncertainty, units and time cuts. Trace a player value to source edition, generator, override, rights and claim.
  Replace a source. Compare incremental and clean products. Preserve genuine ambiguity and distinguish no coverage from absence.
- **007 and 012.** Compare both hosts with the unchanged scene. Unload the destination during an active service and recover a pending handover.
  Round-trip every affected editor property through the player. Keep an empty Orion scene and Courageous as independent controls.

**Exit.** Review the migration map, unresolved items, before and after inventories, host results and rollback rehearsal.
A private baseline requires a separate decision. Leave the live scene in version 1 until then.

## O · Establish a controlled contributor boundary

For 005, 008 and 010–012, bind contributor and reviewer identities to the supplied permissions.
Test wrong roles, revoked permission between review and publish, duplicate delivery, stale parents, overlapping edits, disputed identity and a broken neighbour connection.
Check every derivative after withdrawing a source. Keep cleared exports and exact attribution. Block every unresolved derivative.

Require a clean rebuild from permitted inputs and a repeatable decision history. Revert by publishing an approved successor.
Reject unrecognised capabilities before mutation and repeat the bundled library check on each supported host.

**Exit.** Two independent stores must agree on accepted revisions, holds, dependencies, credits and rollback.
Require explicit authorisation for any external intake or export. A synthetic local policy gives no authority to redistribute survey data.

## P · Measure limits before expansion

For 001, 004 and 006–012, agree on memory, latency, storage, queue, recovery and throughput budgets before measurement.
Increase active regions, unload rates, concurrent edits and delayed events in fixed steps.
Vary actual execution workers separately from sorting workers. Declare units, norms, duration and tolerances before floating-point trials.

Record the first divergent sample, missed deadlines and saturation point. Compare off-screen and visible inventories.
Test hardware graphics separately from software rendering. Require independent observations for predictive claims.

Restrict support to measured profiles. If any agreed budget fails, reduce the workload or return to the last supported release.
Defer distributed scheduling and planetary storage selection until these measurements identify a need.

## Physics hold and source locations

Keep phases 001–002 intact. The [physics supplement](../../plans/2026-12-26-world-physics/ARCHITECTURE.md) lists 241 additions and eight amendments on hold.
Before any request to resume, repeat the allocation check for all 270 entries, reconcile phase 003 with M and phase 016 with checkpoint recovery.
Use N for the later Resolution work. Keep legacy timing and batching. No phase, including 005, has automatic permission to start.

These seven Resolution links in the supplement still use the former root layout. The current targets are shown below.

| Held amendment | Current target |
|---|---|
| `R53` | [Traffic](../../../../Resolution/src/Chepstow/Scene/TrafficFlow.cpp) and [town time](../../../../Resolution/src/Chepstow/SurveyData.cpp) |
| `R28` | [Explorer](../../../../Resolution/include/Chepstow/Scene/Explorer.h) |
| `R21` | [Weather cycle](../../../../Resolution/include/Chepstow/Scene/SceneEnvironment.h) and [registration](../../../../Resolution/src/Chepstow.cpp) |
| `R25` and `R26` | [Wye](../../../../Resolution/src/Chepstow/Wye.cpp) |
| `R335` and `R348` | [Town water](../../../../Resolution/src/Chepstow/WaterTown.cpp) |

## Evidence at every exit

Start behavioural changes with the owning SysML contract and a failing test. Preserve existing tests, proof domains and rejection paths.
Record both revisions, Vanguard pin, input digests, execution profile, commands, observed failures and clean recovery.
Run all configured Vanguard gates in each project and both Resolution release hosts. Keep missing evidence, tools, inventory and timeouts open.

A passing trace establishes linkage. Review the assertions and proof assumptions separately. Record the maintainer decision before changing scope.
