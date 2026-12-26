# Can two districts safely edit the same world?

[Post-implementation audit of phases A to K](../commits/2026-12-26-architecture-audit.md) · Keep physics and external intake on hold. The original review and sequencing remain available below.

**Architecture review · 26 December 2026 · Proposed decisions 001–012**

[Prioritised implementation plan](2026-12-26-world-roadmap.md) · [Field checks](#field-checks) · [Verification record](#verification-record)

**Recommendation. Preserve identity and prevent lost edits before adding another district.**
Treat a compiled scene as one view of a selected Earth revision.
Keep observations, alternative interpretations, authored decisions and scenario predictions independently recoverable.

A contributor who moves a surveyed pipe must be able to correct its position without creating a different pipe.
A later contributor must be able to challenge the route without erasing the survey.
The simulation must identify which interpretation it ran.
Those three operations determine the first implementation priorities.

## Scope and confidence

The review uses the twelve proposed architecture decision records (ADRs) supplied in `Orion-Resolution-ADRs.md`.
No decision has changed status. The numbered checks below preserve the order of the two acceptance groups in each record.
These are review references, not new requirements or proof results.

| Baseline | Evidence and limits |
|---|---|
| Orion `1aee6a81e17e04dfe8762a3862e19a4a1ecb0d3e` | Local main includes physics phase 002. The attachment reviewed `6a04623`. The intervening commit adds numerical evidence and solver guards. |
| Resolution `0f7eea5f6b7b39d57550bc440eb99b654f86b4df` | Reviewed the actual scene, importers, water evidence, controls and publication paths. The proposal lacked this checkout. |
| Both projects | Vanguard `ef3c1d3`. [Orion model](../../../model/Orion.sysml) has 338 requirements. [Resolution model](../../../../Resolution/model/Resolution.sysml) has 350. Counts describe the current contracts only. |

**Observed** means a local probe demonstrated the behaviour. **Partial** means code or a test covers a narrower contract.
**Open** means the reviewed interfaces did not establish the proposed end-to-end guarantee.
No record has complete acceptance evidence across the two projects. Missing evidence is not proof that every implementation path fails.

Source links assume sibling checkouts at the stated revisions. Line references describe those revisions.

## Risk order

| Priority | Records | Exposure if postponed | First decision |
|---|---|---|---|
| Critical · Before shared authoring | 008, 002, 012 | Lost work, false matches, silent field loss | What survives a save, a fork and an import? |
| Critical · Before enduring Earth imports | 001, 003, 004, 005 | Plausible values in the wrong place, unit or era | What makes a fact interpretable and reversible? |
| Critical · Specify now | 010, 011 | Irreproducible claims and packages that cannot be reviewed or distributed | What evidence must travel with each change? |
| High · Before coupled execution | 006, 007, 009 | Duplicate stock, stale writers and unreplayable runs | Who writes each state and when does it become visible? |
| High · Before external publication | 010, 011 | Silent conflict resolution or disclosure of restricted derivatives | Who can approve which outputs for which audience? |

## Field checks

### 001 · Coordinates, frames and precision

**Observed precision risk.** [Orion transforms](../../../include/orion/World.h) store positions as `glm::vec3`.
[Simulation](../../../src/orion/Simulation.cpp) promotes a parent matrix during inversion after local storage.
The [Chepstow convention](../../../../Resolution/docs/Survey.md) uses British National Grid `EPSG:27700` with an `OSTN15` conversion.

Local X subtracts 352000 m from easting. Local Z subtracts northing from 195500 m. Y points up.
[Survey controls](../../../../Resolution/SurveyTest.cpp) already check independent projected values.

**Gap.** A local triple cannot identify a datum, epoch, frame motion or valid interval.
A global float loses centimetre separation at planetary distances. This does not imply a fault in Chepstow’s current local buffers.
Keep visual scale and shear out of physical transformations.

**Work.** Orion owns typed points, displacements, directions and velocities, binary64 origins, rigid composition and unique parent paths at an instant.
Include relative translation and rotation rates for velocity. Rebase before narrowing.
Resolution pins the axes, handedness, scale, horizontal and vertical definitions, survey epoch, transformation resources and regional accuracy budgets.
Read legacy triples as unlocated local coordinates. Hold uncertain heights as evidence.

1. Round-trip 10 mm separation near a 6,400 km origin with less than 0.1 mm separation error. Measure survey error separately.
2. Move and rotate a ship with a raised lift. Rebase the camera. Preserve passenger position and velocity in ship coordinates. Reject cycles, missing motion, expired transforms and ambiguous height before geometry publication.

Controls to extend · Orion `R01`, `R04`, `R25`, `R35` · Resolution `R01`, `R33`, `R57`.

### 002 · Persistent identity and relationships

**Observed reuse.** [World allocation](../../../src/orion/World.cpp) advances a 32-bit local counter. [Project persistence](../../../src/orion/Project.cpp) writes live IDs and parents.
[Resolution surveyAsset](../../../../Resolution/WaterGeneration.cpp) includes source, geometry and a repetition counter in a generated key.
A corrected route can change that key. A key for a representation cannot safely identify the enduring asset.

**Work.** Orion separates immutable 128-bit object IDs, local handles with generation checks, representations and revisions.
Use one canonical textual encoding. Separate transform parents from service, ownership and network edges.
Resolution retains a dated mapping from source namespace, dataset and feature key to object. Keep splits, mergers, replacements and retirements as explicit relationships.

Require review for ambiguous matches. Persist the migration map before sharing a fork. A legacy file cannot reveal every earlier deletion.

1. Create A, B and C. Retire C, save, reload and create D. Preserve the allocator high-water mark and retirement. Repeat migration from the same map.
2. Merge towns that both use local 42. Reject a persistent collision and stale handles. Remap internal edges on duplication. Preserve Play identity and links across unloading. Permit a pipe loop and reject a transform cycle.

Controls to extend · Orion `R01`, `R06`, `R68`, `R92–93` · Resolution `R54`, `R96`, `R325–326`.

### 003 · Quantities and environmental fields

**Partial.** [Quantity](../../../include/orion/Quantity.h) models seven powers and separates temperature points from intervals.
[Profiles](../../../src/orion/PhysicalProfile.cpp) validate settings and supply Earth defaults.
[Phase 002](../../../src/orion/PhysicsEvidence.cpp) compares exponents. Equal powers still admit physically different kinds.
[Water profiles](../../../../Resolution/WaterProfiles.cpp) and [local weather tests](../../../../Resolution/WeatherTest.cpp) are regional integration points.

**Work.** Add explicit kinds for energy and torque, pressure reference and vector frame and sign.
Wrap the existing profile in a constant provider. Pin the provider version and configuration on Play.
Sample at a framed position and instant against a named state revision. Return validity or an unavailable result.
Resolution owns interpolation, original units, uncertainty, conversion and recorded fallback decisions.

Preserve legacy Earth defaults only in their stated context. An uncovered observation cannot silently become an Earth default.

1. Reject torque as energy and addition of temperature points at compile time. Convert 10 kPa gauge with a 95 kPa reference to 105 kPa absolute. Reject missing reference pressure.
2. Change the registry after Play. Repeat reads of the original snapshot across a field boundary and outside coverage. Check provenance and fallback policy.

Controls to extend · Orion `R319–326`, `R328`, `R512` · Resolution `R21`, `R73–75`, `R108`.

### 004 · Three meanings of time

**Partial.** [PhysicalClock](../../../src/orion/PhysicalClock.cpp) stores integer ticks with bounded floating fractions.
[Host stepping](../../../src/orion/Simulation.cpp) limits catch-up. [TownPlay](../../../../Resolution/WaterTown.cpp) stages work and normally polls after 60 host updates.
Acquisition text in [town inputs](../../../../Resolution/WaterTownSources.cpp) does not identify what was known at a historical cut-off.

**Work.** Orion needs distinct scenario offsets, validity intervals and knowledge revisions.
Use checked rational communication boundaries with a common origin. Declare solver input times, maximum step, output periods and interpolation.
Split at events, order ties and fail before advancing an unreachable boundary.
Resolution stores half-open validity intervals, unknown versus unbounded endpoints, append-only corrections and optional civil-time mappings.
Keep preview stepping, 60 Hz hosts, one-second publication and unspecified legacy civil origins.

1. Complete 60 and 100 intervals in 1 s. Fire the event at 1/4 s once. Repeat the same ordering. Pause freezes elapsed time except for explicit steps. Reject overflow before scheduling.
2. Query 2020 using a 2017 survey valid then but first recorded in 2028. Exclude it at the 2027 knowledge cut-off. Include it after ingestion. Preserve 2020 after recording a 2024 demolition.

Controls to extend · Orion `R04`, `R14`, `R315`, `R327` · Resolution `R329–330`, `R335`, `R348–350`.

### 005 · Evidence, assertions and compiled models

**Partial with substantial reuse.** [Generation](../../../include/orion/Generation.h) records observations, units, methods, parents and four evidence classes.
[Generation tests](../../../tests/GenerationTests.cpp) retain alternatives. [WaterGeneration](../../../../Resolution/WaterGeneration.cpp) checks source policy, file size and approved bytes.
The [water tests](../../../../Resolution/WaterEvidenceTest.cpp) check integrity and survey protection. A sealed bundle cannot alone answer why a particular value won at a past revision.

**Work.** Orion provides generic references for subjects, properties, sources, derivations and scenarios.
Resolution separates source records, assertions, selections, compiled fields and predictions. Add reported and simulated origins.
Distinguish unknown, absent, inapplicable and disputed. Two observed covers do not establish the connecting pipe.

Keep an override with author and rationale when inputs change. Mark it for review and walk reverse dependencies.
Start with one water companion manifest. Preserve legacy unknown provenance.

1. Replace roof elevation observations. Keep the footprint and manual door. Rebuild affected fields only and compare with a clean build. Trace the selected height to its inputs.
2. Reimport predicted flow without upgrading it to an observation. Keep the contrary survey. Distinguish missing coverage and confirmed absence.

Controls to extend · Orion `R88–96` · Resolution `R17–20`, `R105–112`, `R331`.

### 006 · Solver ownership and exchange

**Partial.** [Simulation](../../../src/orion/Simulation.cpp) invokes systems and entity callbacks against a mutable runtime.
[ContinuousPlay](../../../src/orion/Continuity.cpp) offers narrower staged publication.
[PumpPower.Outage](../../../../Resolution/WaterProcessTest.cpp) already gates flow on power availability.
A Boolean availability signal cannot account for energy delivery, storage or losses.
[Phase 002 guards](../../../src/orion/SolverLimits.cpp) validate a buffer. They do not commit a coupled group.

**Work.** Orion validates one writer per field and interval, read sets, phases and typed ports.
Each exchange needs quantity kind, units, sign, time support, integration rule, validity, fallback and tolerance.
Stage from one baseline. Reconcile interfaces and residuals before publishing. Defer external effects.
Resolution assigns requested power to the controller, delivered energy to the network and transferred volume to hydraulics.

Require bounded iteration or a documented lag for cycles. Restart each iteration from the same baseline.

1. Interrupt pump supply at 0.5 s. Verify both volume entries, stored and delivered energy, useful work and losses against the independent fixture.
2. Reject duplicate authority. Force non-convergence after staging. Preserve clock, private state, queues, random streams and side effects. Retry against a clean execution.

Controls to extend · Orion `R11`, `R71`, `R76`, `R83`, `R312`, `R317`, `R513`, `R520` · Resolution `R91`, `R330`, `R336–337`.

### 007 · Partition ownership and residency

**Partial.** [World](../../../include/orion/World.h) lists resident entities. [Inspection](../../../src/orion/control/Tools.cpp) pages by local ID with `nextAfter`.
[SceneStream](../../../../Resolution/SceneStream.cpp) and [terrain tiles](../../../../Resolution/TerrainTiles.cpp) support local presentation.
[Town installation](../../../../Resolution/WaterTown.cpp) assigns services. None of these alone fences a remote owner after handover.

**Work.** Orion separates existence, coverage, residency, authority and visibility.
Return resident, known unloaded, retired, absent under complete coverage or unknown. Report storage failure separately.
Bind continuation to region, representation and revision. Preserve the old complete local query.
Resolution separates survey extent, administrative district, render tile and solver partition.

Only a committed transfer increments the ownership epoch. Keep labelled read copies and reject earlier writers.

1. Unload one pipe endpoint. Preserve the edge. Stall without a declared substitute. Partial coverage cannot imply zero demand or demolition.
2. Interrupt a vehicle handover with one pending arrival. Retry with one owner and one arrival. Reject a delayed write. Aggregate and expand a population with the same count. Block unsupported reconstruction.

Controls to extend · Orion `R01`, `R12`, `R67–68` · Resolution `R11`, `R52–53`, `R326`.

### 008 · Persistence, transactions and migrations

**Observed lost update.** [Project publication](../../../src/orion/Project.cpp) synchronises a temporary sibling and renames it.
The writer takes a path and world. It has no expected durable base argument or parent directory synchronisation.
[Control](../../../src/orion/control/Control.cpp) compares a per-session revision.

[Generation publication](../../../src/orion/GenerationFile.cpp) also calls the file helper.
[Chepstow](../../../../Resolution/Chepstow.world) is a version 1 scene. [Town pins](../../../../Resolution/WaterTownSources.cpp) already bind input bytes to a separate approved digest.

**Work.** Separate first creation from replacement. Require atomic no-replace creation.
For edits, lock the shared publication point, reread and compare the durable base, then stage a complete new root.
Preserve intended permissions. Synchronise data before replacement and the directory afterwards.

A failed final synchronisation leaves durability uncertain. Inspect the root before any retry.

State the limits for non-cooperating writers. Use a controlled store where strict exclusion matters.

Orion versions the envelope and each component. Distinguish omitted, null and default.
Keep optional unknown data losslessly or open read-only. Refuse execution without required capabilities.
Resolution separately versions evidence, artefacts and checkpoints. Validate a fresh-path migration before switching references.

Keep the original and require a loss report for explicit downgrade.

1. Round-trip hierarchy, linked mesh, light, scripts and a deleted high ID. Retry with the same identity map. Include unknown extensions and the legacy deletion limitation.
2. Race two creators and two editors of one base. Each race needs one winner and a recoverable draft. Inject failures before and after rename. Inspect permissions, status and complete surviving contents.

Controls to extend · Orion `R02`, `R05–06`, `R13`, `R96` · Resolution `R102`, `R106`, `R112`, `R327`, `R334`.

### 009 · Determinism and reproducible execution

**Partial.** [Generation](../../../include/orion/Generation.h) pins a generator and seed.
[Water workers](../../../src/orion/Continuity.cpp) stage 60 inputs for one second and accept one to eight workers.
[Traffic](../../../../Resolution/TrafficFlow.cpp) seeds choices. [Town controls](../../../../Resolution/WaterTownTest.cpp) compare published work.
These local properties do not define cross-module replay. An opaque callback can retain unrecorded state.

**Work.** Record legacy execution order first. Define a supported execution profile for each module.
Sort events by boundary, phase, stable system key, persistent subject and sequence.
Key random streams by scenario, process and object with a versioned algorithm.

Fix sensitive reductions and tie rules. Compare discrete outcomes exactly. Bound continuous differences by field, unit, horizon and residual.

Only promise byte equality for explicitly pinned profiles.

Resolution pins the selected world, sources, generators, starting state, environment, time map and interventions.
Orion records engines, extensions, schedule, numerical settings, workers, streams and effective input events.
A checkpoint must restore private state, pending work, authority and time. Mark other modules as restart unsupported.

1. Repeat the outage with reversed import order and different supported worker counts. Compare ordered events, threshold decisions and bounded continuous results.
2. Restore a midpoint checkpoint and compare with an uninterrupted run. Alter an intervention and locate the first divergent boundary and field. Reject missing dependencies. Label unsupported profiles.

Controls to extend · Orion `R04`, `R93–94`, `R315–317` · Resolution `R330`, `R335`, `R342–344`, `R348–350`.

### 010 · Verification claims and composition

**Partial.** Both [Orion](../../../verification/TCB.md) and [Resolution](../../../../Resolution/verification/TCB.md) distinguish hand-written mathematical properties from implementation behaviour.
[Phase 002 tests](../../../tests/CorePhysics002Tests.cpp) inspect active bindings and independent numerical fixtures.
[Commissioning](../../../../Resolution/WaterCommissionTest.cpp) distinguishes workload identity, limits and incomplete outcomes.
Passing a model obligation does not establish physical applicability to a particular survey.

**Work.** Use the existing requirement ID as the claim anchor. Record the owner, statement, scope, assumptions, guarantee, code mapping, method, bounds, tool versions and trusted base.
Pin the evidence, implementation, dependency versions and invalidation rules.
Separate structural, mathematical, implementation, numerical and empirical evidence.
Distinguish proved under assumptions, bounded, tested, contradicted, unknown and stale.

Unknown includes timeout. Require explicit discharge of every port assumption. Keep unresolved obligations visible.

1. Pilot history eviction and water balance. Change a port unit or interval. Invalidate only dependent claims. Preserve history evidence. Inject timeout and verify an unknown result.
2. Give two locally balanced stores different interface amounts. Reject the composition. Keep independent regional calibration and evaluation data separate from conservation evidence.

Controls to extend · Orion `R02`, `R19`, `R71`, `R511–521` · Resolution `R339`, `R343–346`.

### 011 · Contributions, reconciliation and publication

**Partial inputs, open workflow.** [Orion generation](../../../src/orion/Generation.cpp) validates candidate evidence and [bundle loading](../../../src/orion/GenerationFile.cpp) checks the payload.
[Resolution’s register](../../../../Resolution/ASSETS.json) and [asset checker](../../../../Resolution/tools/assets.py) already distinguish redistribution states.
[Operating releases](../../../../Resolution/WaterPublication.cpp) check installed data. These gates do not merge concurrent assertions or determine each derivative’s audience.

**Work.** Resolution owns the immutable base, contributor identity, coverage, rights, generator configuration, object matches, changes, overrides, dependencies and verification results.
Use a contribution ID and payload digest. Return the original receipt for identical content. Reject changed content under the same ID.

Compare base, current and proposed assertions by object, property and overlapping validity.
Preserve competing observations. Require a versioned rule or review decision for selection.

Validate adjacent networks, boundaries and affected claims before changing the published root.
Orion supplies bounded reading, dependency and validation interfaces. No contributor code runs during ingestion.

1. Merge an elevation correction and a route edit. Repeat delivery twice. Retain manual intent, hold disputed identity and detect a broken boundary. Keep the old publication on failure.
2. Mark one source unresolved for redistribution. Follow transitive dependencies, hold affected outputs and retain independently cleared ones. Export attribution by audience. Supply a recipe only when authorised.

Controls to extend · Orion `R88–96` · Resolution `R13`, `R105–112`, `R327`, `R338`, `R346`.

### 012 · Engine, extensions and regional policy

**Observed adapter difference.** [Orion build](../../../CMakeLists.txt) supports a project module. [Resolution build](../../../../Resolution/CMakeLists.txt) selects Chepstow.
[Light](../../../include/orion/World.h) defaults to 180 degrees. [Project files](../../../src/orion/Project.cpp) support a cone.
The [control schema](../../../src/orion/control/Schema.cpp) and [inspection output](../../../src/orion/control/Tools.cpp) expose colour and intensity only.
The update path starts with the existing light, so an intensity edit already retains its angle.

[Current bounds tests](../../../tests/ControlTests.cpp) compare the returned light with an exact two-field object. Unconditionally expanding that response risks breaking clients.

**Work.** Orion supplies versioned descriptors for types, quantities, frames, defaults, optional fields, ranges, visibility and permissions.
Use the same candidate validation in editor, control and import. Keep semantic checks in the domain.

Negotiate expanded inspection. Keep existing source integrations and test [Courageous](../../../projects/Courageous/CourageousTests.cpp) independently.
Resolve capabilities before granting write access. Executable modules require separate trusted installation.

Resolution owns Earth configuration, interpretation, inventory and release decisions. Require a second unrelated fixture before promoting a regional rule.

1. Round-trip 30 degrees through file, inspection, dry run, edit, undo, save and player. Accept 180 and the interval from 1 inclusive to 90 exclusive. Reject 90. Preserve the angle on intensity-only edits.
2. Build a local scene and Courageous without Resolution or geographic downloads. Reject a missing required module without partial mutation. Confirm that a data package cannot activate native code.

Controls to extend · Orion `R03`, `R06`, `R09–10`, `R12–15` · Resolution `R02`, `R13`, `R334`.

## Verification record

The review used local development binaries for Orion and the local Release test executable for Resolution.
The following focused controls passed. They are a baseline for migration, not results for the proposed acceptance groups.

| Root | Result | Reproduction |
|---|---|---|
| Orion | 33 passed | Run the first command below with the development preset configured. |
| Resolution | 17 passed, including `TownBenchmarks.Identity` | Run the second command with the installed water inputs. |

```sh
ctest --preset headless -R '^(Hierarchy|Edits|Persistence|ModelProtocol|ModelEditing|ModelPreview|PhysicalProfileSessionConstants|PhysicalClockSubtick|CandidatePublication|WaterRollback|GenerationIdentity|ObservationRetention|StableGeneration|PhysicsEvidenceObjective|PhysicsReferenceOracle|SolverLimitsStability)[.]'
```

```sh
SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1 ./build/walk_test --gtest_filter='SurveyGrid.*:PropertyRegister.*:AssetRegister.*:InputIntegrity.*:FieldEvidence.*:SurveyProtection.*:WaterPublication.*:PumpPower.*:TownSessions.*:TownCadence.*:TownEquivalence.*:TownBenchmarks.*:LocalWeather.*'
```

A disposable probe linked the local Orion core library. It used a fresh temporary project and no survey data.

| Probe | Observation | Limit of inference |
|---|---|---|
| Create A, B and C, erase C and save. Create D in memory and after reload. | C had ID 3. D received 4 in memory and 3 after reload. | Demonstrates local allocator reuse across saves. |
| Load two drafts. Add D in the first. Rename A differently in each. Save first then second to one path. | Both saves returned. The reopened scene held the second name and only two entities. | Demonstrates stale replacement through the file API. No simultaneous process race or crash was injected. |
| Save and reload a light with a 30 degree cone. Try 90 degrees. | 30 survived. Validation rejected 90. | File path only. The complete adapter test is outstanding. |
| Assign 6400000 and 6400000.01 metres to two global float X positions. | Their stored difference was zero. | This tests unsafe global representation. It does not measure survey accuracy. |

The earlier intermittent water benchmark failure remains unexplained. This run did not reproduce it.
No proposed acceptance group is declared complete. No new physics, model allocation, public schema or accepted decision was introduced.
