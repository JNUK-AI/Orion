# World physics after the architecture trials

**Decision on 26 December 2026 · Keep implementation on hold.** Retain phases 001 and 002. Phase 003 is the next candidate for review. It has no approval to start. The [joint audit](../../reports/commits/2026-12-26-architecture-audit.md) and [regional audit](../../../../Resolution/docs/reports/commits/2026-12-26-architecture-audit.md) explain the open evidence.

Use this supplement for current dependencies and file locations. Use the [locked plan](PLAN.md) for the captured intent, work packages, numeric limits and original prerequisites. The [crosswalk](architecture-crosswalk.csv) gives each requirement, phase, area, original target, suite, status, relevant decisions and current entry point or next check. Decision numbers in the crosswalk apply to the phase. They do not assert individual proof coverage.

## Reconciled inventory

| At Orion `afdb368a904a` and Resolution `c8be15b0ec1e` | Orion | Resolution |
|---|---:|---:|
| Active at capture | 317 | 350 |
| Physics additions already implemented | 21 | 0 |
| Architecture additions | 22 | 19 |
| Active now | 360 | 369 |
| Held additions | 181 | 60 |
| Held amendments to active requirements | 1 | 7 |
| Conditional total if only this plan changes the models | 541 | 429 |

The master and the 25 phase sheets agree on all 270 rows. The 262 additions include 21 in service. The eight original amendment texts still match the active models after whitespace and markup normalisation. Their original control suites and proof files exist. Proposed amendment text remains inactive.

The 241 remaining additions use `O.R339–510`, `O.R522–530` and `R.R351–410`. None occupies a current model identifier, verification definition, registered suite or proposed new file path. They share 28 planned Orion files and 14 planned Resolution files.

Check again immediately before allocation. Check names in the intended namespace and confirm module dependencies at that point. Keep `O.R17` retired and `O.R329–338` vacant. Architecture now occupies `O.R531–552` and `R.R411–429`.

The original graph has no cycle. Phase 025 reaches all earlier phases. Phase 005 can follow 001 in that graph and phase 021 does not depend on 019.

Neither fact permits an early start. Apply the hold to every outstanding branch. Require 019 and 021 together for 022. Start replay controls at the first transaction and extend them in 016.

## Remediation status

The [Orion controls](../../reports/commits/2026-12-26-architecture-remediation.md) address the missing transfer equation and mismatched numerical evidence.
The [reviewed district trial](../../../../Resolution/docs/reports/commits/2026-12-26-architecture-remediation.md) now feeds the selected valve opening into the compiled controller.
The trial exercises the exact clock, staged handover, interrupted retry and fresh process replay for a bounded schedule.
The remaining decision requires review of these limits and explicit approval. Keep the live update path and all held work packages unchanged.

## Before a decision on phase 003

1. **Close the two negative controls.** Reject an undeclared transfer, a missing or repeated account leg and a mismatched numerical guarantee. Include correct transfers across independent laws, a valid bound and clean retry. The [observed controls](../../reports/commits/2026-12-26-architecture-audit.md#equation-and-negative-controls) define the initial failures.
2. **Agree on one clock.** [Physical sessions](../../../src/orion/Simulation.cpp) pass a tick to the legacy update. [Schedule](../../../include/orion/Schedule.h) can stage a copy for one exact host interval. [Exchange](../../../src/orion/Exchange.cpp) uses integer milliseconds in the trial. One 60 Hz tick lasts $50/3$ ms.

   A conversion to whole milliseconds loses the boundary. For example, 3000 units per second represent 60 Hz, 100 Hz and 1 ms exactly. They cannot represent 1/7 s. Admit an exact common scale or rational instants for every participating period and event. Reject overflow before mutation. Test pause, manual step, a split, a long run and retry.
3. **Agree on one commit.** Freeze the selected world revision, owners, epochs, profile, providers and time cuts. Include pending events, streams, solver histories, in-flight transfers and the effect queue.

   Stage all participants against that version. Check ownership and balances before one publication. Expose effects once after success. Isolate callbacks that can mutate shared state during staging. Keep a rejected diagnostic outside the rolled-back state.
4. **Demonstrate the join on a small fixture.** Feed an approved regional input into an actual run. Interrupt during transfer, unload the destination and resume in a fresh process. Compare events, accounts and effects with a clean run. Change the input and explain the first difference.

   This establishes the boundary needed for implementation. The complete checkpoint product remains in phases 016 and 023.
5. **Review with Jonathan Noble.** Record evidence, open assumptions, profile limits and the compatibility policy. Obtain explicit approval before edits to physics models, tests or code. The regional accuracy and external intake decisions stay separate.

## Phase 003 accounting scope

| Held requirements | Architecture to reuse | Missing demonstration |
|---|---|---|
| `O.R339–344` | Typed quantities, frames and boundary checks | Mass, energy, linear and angular momentum, charge and field transport need distinct quantities and valid reference frames. A pump volume alone cannot prove mass conservation. |
| `O.R345–348` | Ownership, directed ports and evidence records | Enumerate stores and conversions. Trace one shared debit, each credit and every loss. Reject duplication and omissions. |
| `O.R349–353` | Persistent keys, fenced ownership and residency | Include exports, imports and in-flight stocks through unload and recovery. A missing neighbour must stall or supply an explicit boundary. |
| `O.R354–358` | Independent references, declared solver limits and staged exchange | Check signed residuals at every candidate boundary. Reject non-finite values and excessive error before any visible update. Preserve exact integer controls. |
| `O.R522–526` | Dependency review and ordered events | Accumulate drift across accepted intervals only. Preserve rejected evidence and identify the earliest attributable transfer. Compare the restored coupled state with its predecessor. |

Keep strict enforcement. A solver must declare its applicable absolute and relative limits, units and scale before the run. An exact count has zero tolerance. A passing residual cannot excuse missing data. The approved limits in the [phase sheet](phases/phase-003.MD) still apply.

Retain `RunoffCarry.Fractional`, `WaterSecond.Playback`, `WaterRollback.LateError` and `PhysicsEvidenceObjective.ActiveProofs`. The [binding control](../../../tests/CorePhysics002Tests.cpp) selects all `tests/CorePhysics` entries and expects 21 today. Adding 25 matching entries requires an exact set of 46 with distinct active suites and obligations. Update that expectation with the model. Reject missing, duplicate and unexpected bindings. Preserve the trace, proof and behavioural gates.

## Dependencies and exit evidence by phase

The following checks supplement the original phase exits. They describe future work unless the row says retained.

| Phase | Integration and control |
|---|---|
| 001 · Retained | Reuse `O.R319–328`. Keep universal constants fixed. Pin configurable environmental conditions and reconcile profile defaults with field kind, reference, provenance and missing coverage. |
| 002 · Retained | Reuse `O.R511–521`. Keep reference values independent. Record observable, unit, domain, bounds and evidence version before using results in a composite claim. |
| 003 · Conservation | Apply the entry decision and accounting table above. Keep a single publication boundary. |
| 004 · Bodies | Bind persistent identities and inertial frames. Rebase and repeat free fall. Compare optional mutual gravity with the independent control. |
| 005 · Materials | Version the catalogue, source terms, units and permitted uses. Resolve installed capabilities before selecting a material. |
| 006 · Contact | Assign one contact owner across a seam. Compare impulses, frictional heat and retry under reversed iteration. |
| 007 · Heat | Distinguish temperature points and differences. Balance latent heat and retain phase state at a checkpoint. |
| 008 · Damage and reactions | Track reactants, products, combustion, degradation and fragments across identity changes. Retain provenance and random streams. |
| 009 · Fluids | Distinguish volume and mass. Transfer momentum and energy once at moving or unloaded boundaries. |
| 010 · Atmosphere | Pin forcing, planet frame and time. Distinguish observation, forecast and fallback. Account for water and heat at each interface. |
| 011 · Acoustics | Check propagation delay across partitions and conserve wave energy independently of audible playback. |
| 012 · Electromagnetic exchange | Track signed charge, forces, field energy and momentum against the same frame and interval as matter. |
| 013 · Circuits | Join electrical ports to conversion and thermal accounts. Split a supply failure inside an interval and retry. |
| 014 · Waves and optics | Check travelling radiation, flux, absorption and delay across a seam. Count absorbed energy once when heating matter. |
| 015 · Magnetic and electronic effects | Pin geomagnetic, atmospheric electricity and semiconductor inputs. Repeat a threshold event under the supported execution profiles. |
| 016 · Replay | Extend the early controls to all domains. Vary actual worker scheduling. Reject partial checkpoints and missing generator revisions. Compare discrete order and bounded continuous differences separately. |
| 017 · Regional time | Bind the survey frame, simulation epoch and civil rules to one profile. Repeat pause, step and a civil clock transition. |
| 018 · Regional residency | Trace terrain, materials and support to approved evidence. Keep off-screen state and recover a pending handover. |
| 019 · Travel | Retain legacy movement. Check traction, contact identity and one crossing event under a changed camera origin. |
| 020 · Weather | Version observation selection and permissions. Reproduce old knowledge cuts and reject prediction feedback as measured input. |
| 021 · Wye | Join stage, current, rain, runoff and drainage to one boundary ledger. Compare manual, asynchronous legacy and synchronous coupled updates. |
| 022 · Equipment | Join transport and water dependencies to power by persistent key. Repeat the outage with an unloaded endpoint and verify recovery. |
| 023 · Persistence | Save a versioned scenario separately from the authored world. Recover clock, queues and selected revision. Compare accelerated and ordinary runs. |
| 024 · Inspection | Show units, frames, owners, selection, residuals, uncertainty and stale claims in both hosts. Keep inspection read-only during retry. |
| 025 · Release | Repeat isolated and regional builds, full verification, permission closure, hardware checks and performance budgets. Report limits for every execution profile. Require independent observations for any predictive claim. |

## Amendment locations and compatibility

The captured symbols express intent. Use these current code paths when the corresponding phase is approved. Preserve each existing suite and add rejection, recovery and legacy controls.

| Contract | Current entry and required distinction |
|---|---|
| `O.R27` | [WalkerFall::advance](../../../src/orion/Navigation.cpp) keeps 9.81 m/s² in legacy mode. A physical session uses profile gravity. |
| `R.R53` | [Traffic::update](../../../../Resolution/src/Chepstow/Scene/TrafficFlow.cpp) and [townTime](../../../../Resolution/src/Chepstow/SurveyData.cpp) own resident timing. Preserve current civil time on legacy startup and resume. |
| `R.R28` | [Explorer](../../../../Resolution/include/Chepstow/Scene/Explorer.h) contains `accelerate`. The proposed `groundAcceleration` helper is absent. Preserve the 30 m/s² demand and apply traction only in the selected physical mode. |
| `R.R21` | [WeatherCycle](../../../../Resolution/include/Chepstow/Scene/SceneEnvironment.h) and [registration](../../../../Resolution/src/Chepstow.cpp) must select one weather source. Preserve the legacy preset cycle. |
| `R.R25–26` | [Wye::animate](../../../../Resolution/src/Chepstow/Wye.cpp) is the current path. `surfaceStage` and `currentSample` are proposed helpers. Preserve the 240 s cycle and 0.24 m/s visual limit in legacy mode. |
| `R.R335` | [TownPlay::advance](../../../../Resolution/src/Chepstow/WaterTown.cpp) handles pending work. `publishInterval` is a proposed helper. Complete outstanding legacy work before one paused advance. |
| `R.R348` | Keep the existing 60 tick batch and asynchronous `submitSecond` path. A coupled step must synchronously commit exactly 1/60 s. Prevent a second application of the same forcing. |

For a repeat audit, compare the sorted eight columns of all `ADD` and `MODIFY` rows in the phase sheets with the master. Group by repository and identifier. Check the model, verification definition, local proof file, registered test inventory and target path for each group. Compare the original amendment sentences with the current model before using the proposed text. Regenerate the crosswalk whenever an allocation or entry point changes.
