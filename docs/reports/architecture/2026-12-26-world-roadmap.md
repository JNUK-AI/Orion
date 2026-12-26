# A shared Earth model for Resolution

[Post-implementation audit of phases A to K](../commits/2026-12-26-architecture-audit.md) · Keep physics and external intake on hold. The original review and sequencing remain available below.

**Proposed architecture implementation plan · 26 December 2026**

[Evidence, controls and all 24 acceptance groups](2026-12-26-world-review.md) · [Delivery order](#delivery-order) · [Acceptance run](#two-district-acceptance-run) · [Restart decisions](#restart-decisions)

**First outcome.** Two editors can safely disagree about the same pipe.
A reviewer can identify the pipe across imports, inspect both sources, retain a manual correction and reconstruct either published interpretation.
A scenario can reproduce the selected revision without changing the evidence behind it.

**Status.** Physics implementation stays on hold. Jonathan Noble approved decision 012 for Phase B only on 26 December 2026. Jonathan Noble approved decision 008 for Phase C only on 26 December 2026.

On 26 December 2026 Jonathan Noble approved decision 002 and the migration scope of decision 008 for Phase D. Jonathan Noble approved decisions 001 and 003 for Phase E on 26 December 2026. Jonathan Noble approved decision 004 for Phase F on 26 December 2026.

Jonathan Noble approved decision 005 and the field scope of decision 003 for Phase G on 26 December 2026. Jonathan Noble approved decision 006 for Phase H on 26 December 2026. Jonathan Noble approved decisions 007 and 009 for Phase I on 26 December 2026. Jonathan Noble approved decision 010 for Phase J on 26 December 2026. Jonathan Noble approved decision 011 for Phase K on 26 December 2026. External contributions still require a separate decision.

The phase letters distinguish architecture work from the numbered physics programme.
The plan orders delivery and proposes tests. Requirement wording and allocations remain subject to separate review.

## Delivery order

| Phase | Priority and accountable lead | Requires | Main output | Acceptance groups |
|---|---|---|---|---|
| A | Critical · both maintainers | Current checkouts | Compatibility corpus, claim and contribution contracts | 010 and 011 start here |
| B | Critical · Orion authoring | A | Common field validation and capability checks | 012.1–2 |
| C | Critical · Orion storage | A | Conflict-safe local publication | 008.2 |
| D | Critical · Orion storage and Resolution import | B, C | Versioned envelope, object identity and migration | 002.1–2, 008.1 |
| E | Critical · Orion geometry and Resolution survey | B, D | Framed observations and quantity kinds | 001.1–2, 003.1 |
| F | Critical · Orion time and Resolution data | D | Scenario boundaries and historical queries | 004.1–2 |
| G | Critical · Resolution evidence | E, F | Reversible compilation and field sampling | 003.2, 005.1–2 |
| H | High · Orion simulation | G | Single-process exchange with rollback | 006.1–2 |
| I | High · Orion runtime and Resolution networks | H | Residency, ownership and reproducible restart | 007.1–2, 009.1–2 |
| J | High · both verification owners | G, H, I | Proof dependencies and composition verdict | 010.1–2 |
| K | High · Resolution publication | J | Reviewed contributions and scoped export | 011.1–2 |

B and C can proceed together. E and F can proceed together once the identity contract is stable.
Start the evidence and merge examples in A. Exercise them at each phase.
Do not wait for J to record assumptions or for K to preserve disputed observations.

```mermaid
flowchart LR
    A[Freeze controls] --> B[Shared authoring]
    A --> C[Safe publication]
    B --> D[Identity and migration]
    C --> D
    D --> E[Frames and kinds]
    D --> F[Time and history]
    E --> G[Compile evidence]
    F --> G
    G --> H[Coupled exchange]
    H --> I[Ownership and replay]
    G --> J[Assurance]
    H --> J
    I --> J
    J --> K[Contributions]
```

## Decisions to settle before implementation

These are recommendations for the maintainers. They do not change the proposed records.

| Decision | Recommended first policy | Revisit when |
|---|---|---|
| What is authoritative? | An immutable Resolution revision selects assertions. A world file points to it. A compiled artefact or checkpoint never becomes survey evidence through a save. | Offline editing requires a portable subset with its own declared coverage. |
| Who allocates identity? | One durable namespace per migrated baseline. Issue opaque IDs once. Keep a separate mapping for every source. Escalate competing matches to the identity reviewer. | Independent offline creation needs reconciliation across disconnected namespaces. |
| Who can publish? | Contributors submit proposals. A designated regional reviewer selects interpretations. A release maintainer checks rights and signs off the root. | Multiple publishing authorities share a boundary or object. |
| Which writers are protected? | Use one local store with cooperating writers. Deny writable access when safe publication cannot be established. | Shared storage or an external writer enters scope. |
| What does a correction change? | Append the assertion and selection. Rebuild downstream artefacts only. A rollback creates a new selection and preserves earlier knowledge. | Retention rules require redaction or removal of a source. |
| Which guarantees survive a fork? | Pin the parent revision, namespace, schemas and claim dependencies. A diverging scene stays on a scenario branch until reviewed. | A fork changes its coordinate frame, object mapping or governing policy. |

**Publication boundary.** Use three separate commit points. A document save commits an author’s draft.
Review publishes an immutable regional selection. A simulation step commits a branch-local interval.
Each operation records its own parent and outcome. Success in one operation grants no permission to publish another.

**Minimum lineage.** Follow a published field backwards from the output manifest to its compiled artefact, selected assertion, derivation inputs and source locator.
A forward query from a replaced source lists affected outputs, claims, overrides and neighbouring boundaries.
Both queries must work on an earlier selected revision.

## Delivery packages

### A · Preserve the baseline and agree the first contracts

[Phase A controls and decision register](../commits/2026-12-26-architecture-a.md) · [Chepstow inventory and review](../../../../Resolution/docs/reports/commits/2026-12-26-architecture-a.md)

- **Orion.** Capture version 1 scenes with hierarchy, deleted highest ID, linked mesh, unknown key, script and cone. Include an empty document and Courageous.
- **Resolution.** Freeze a private Chepstow control manifest. Record source availability, asset rights, tool revisions and the distinction between a local input and a publishable output.
- **Together.** Name a maintainer for each decision. Review the twelve proposals separately. Record acceptance, supersession and implementation issues only after approval.

Start with three small records. Store examples with schema versions and invalid examples.

| Record | Minimum information | Decision owner |
|---|---|---|
| Object mapping | Project namespace, source and feature keys, validity, object ID, representation ID, match decision and predecessor edges | Resolution identity reviewer |
| Claim | Requirement, owner, guarantee, assumptions, dependencies, scope, method, bounds, implementation revision, result and evidence locator | Owning project |
| Contribution | ID, digest, immutable parent, contributor, coverage in space and time, method, sources, rights, changes, overrides and affected claims | Resolution publisher |

**Exit.** Reproduce the review probes and record which existing behaviours must remain compatible.
Demonstrate a history claim and a water claim with different evidence. Show one disputed identity and an uncleared source in the sample contribution.
**Recovery.** Keep the corpus immutable. Never write test outputs into the source scenes.

### B · Prove one common authoring path

[Phase B decision and implementation](../commits/2026-12-26-architecture-b.md) · [Survey admission](../../../../Resolution/docs/reports/commits/2026-12-26-architecture-b.md)

Orion starts with `Light.halfAngle`. Trace validation from the file reader through editing, inspection, undo and player load.
Pilot one descriptor in `World.h`, `Project.cpp` and `control/Schema.cpp`. Use the same validator from `control/Tools.cpp` and the editor.
Keep domain checks in their owning module. Declare inspection visibility, write access and runtime-only data.

Resolution lists the module and schema capabilities that a package requires. Resolve them before opening a writable session.
Build independent projects without geographic inputs. Separate installed executable code from submitted data.

**Exit.** Pass both 012 groups, including old clients and intensity-only edits. Record a missing-module diagnostic before any write.
**Recovery.** Preserve the previous inspection shape until capability negotiation succeeds. Keep unsupported documents read-only.

### C · Protect writes before introducing migration

Orion audits every caller of `publishFile`, including generated bundles. Separate atomic creation from replacement against an expected durable parent.
Use a shared lock for cooperating local writers. Check the parent inside that lock. Define lock scope across equivalent paths.
Decide how the store reports success, conflict, failure before replacement and uncertain durability afterwards.

Resolution stages immutable bundle members first. Publish one root referring only to validated members.
Retain the losing draft and parent revision. Test a package with one missing member.

**Exit.** Pass 008.2 in independent processes, including injected write, rename and directory synchronisation failures.
**Recovery.** Inspect the installed root after ambiguous completion. Never retry blindly or overwrite a winning edit.

### D · Migrate one project without changing object meaning

Orion adds opt-in version 2 output at a fresh path. Persist the namespace, local allocator high-water mark and legacy mapping in one migration result.
Keep numeric handles for existing control sessions. Tie new lookups to a document generation.
Define typed edges and revisioned representations. Branch Play without duplicating identity.

Resolution migrates one water asset first. Preserve the old geometry key as a representation alias.
Test a corrected route, two same-name objects, a split and a merge. Record ambiguity for review.
Do not infer an earlier deletion that the source never recorded.

**Exit.** Pass 002.1–2 and 008.1. Compare semantic content and linked asset resolution after moving to the fresh path.
**Recovery.** Keep the version 1 root and the migration map. Retry from the same namespace. Require explicit lossy export for downgrade.

### E · Locate and interpret one observation

Orion adds a rigid frame graph with checked time validity and binary64 composition.
Test moving frames independently of the visual transform hierarchy.
Extend the existing dimensional types at ambiguous boundaries. Pilot gauge pressure on a hydraulic input.

Resolution wraps the Chepstow grid conversion in a regional adapter.
Retain original observations, vertical reference, epoch, resource versions, uncertainty and units.
Select one measured elevation and a separate synthetic ambiguous height.

**Exit.** Pass 001.1–2 and 003.1. Keep the existing independent survey controls and local rendering convention.
**Recovery.** Quarantine unresolved observations. Continue reading unlocated local scenes without inventing geographic coordinates.

### F · Separate simulation progress from historical knowledge

Orion wraps the 60 Hz clock for exact schedules. Declare phase, tie order and input support for two deterministic test participants.
Validate representable periods and event splits before starting. Preserve local floating subticks for internal numerical work.

Resolution defines half-open validity, append-only knowledge revisions, source acquisition and scenario mapping.
Keep unknown endpoints distinct from open-ended intervals. A prediction belongs to its scenario even after later inspection.

**Exit.** Pass 004.1–2. Include a non-aligned event in addition to the quarter-second control. Preserve pause and manual preview semantics.
**Recovery.** Replay from the last committed boundary. Keep earlier knowledge revisions queryable.

### G · Compile an explainable district

Orion adapts the constant Play profile to a versioned provider. Return value, validity and provenance or an explicit unavailable result.
Require a framed position, an instant and a snapshot. Reject missing inputs unless a declared fallback applies.

Resolution extends `WaterGeneration.cpp` and `WaterTownSources.cpp` through a companion manifest.
Record each assertion with object, property, origin, value or absence, units, frame, uncertainty, rights and both time axes.
Record the selection policy, alternatives and manual rationale. Derivations list inputs, parameters, generator and random stream.

**Exit.** Pass 003.2 and 005.1–2. Trace compiled values back to raw evidence. Compare incremental and clean rebuilds, including the unrelated door.
**Recovery.** Restore the preceding selection root. Retain rejected source assertions and the review queue.

### H · Exercise one transaction with synthetic participants

Use a single-process test coordinator and scripted responses. Defer production conservation solvers.
Orion validates ownership and ports before admission. Follow the candidate and publication pattern from `ContinuousPlay`.
Stage the clock, queue, private state, pending effects and random state together.
Require a declared cycle resolution rule with a hard iteration limit.

Resolution binds the controller, power supplier and hydraulic endpoints. Exercise both the normal exchange and disagreement between ports.
Keep legacy behaviours in their recorded order outside the trial group.

**Exit.** Pass 006.1–2 using the acceptance run below. Prove that retry cannot double count the transfer.
**Recovery.** Discard every participant’s candidate and deferred effects. Expose failure and the age of the last good revision.

### I · Make unloading and restart safe

Orion introduces a revision-bound lookup and a single owner per interval. Keep read-only replicas labelled with revision and validity.
Stage transfer of queued events with the authority change. Reject old epochs.
Support checkpoints only where every involved module declares and restores its state.

Resolution assigns synthetic partitions independently of render tiles. Add a crossing vehicle, a pending event and a population aggregate.
Pin the environment, inputs and execution profile. Capture the first divergence with object, field, boundary and expected result.

**Exit.** Pass 007.1–2 and 009.1–2 under reversed imports and all supported worker profiles.
**Recovery.** Retain the old owner until commit. Abort a failed transfer without advancing its epoch. Reject incomplete checkpoints.

### J · Establish what each result actually proves

Orion links claims to upstream guarantees, checked preconditions and unresolved assumptions.
Track the model, linked implementation, dependency versions and evidence lifetime. Use `R02` history eviction as an independent control.
A proof over real numbers needs a separate floating-point argument or measurement.

Resolution compares a synthetic balance with a separate regional applicability assessment.
Reserve independent evaluation observations outside calibration.
Expire affected evidence on a source, interval, unit, policy or solver change.

**Exit.** Pass 010.1–2. Show the dependency path for every stale claim. A timeout cannot produce a passing verdict.
**Recovery.** Preserve historical results against their original revision. Hold publication where required evidence is unresolved.

### K · Admit another contributor through local review

Resolution accepts bounded data packages against a retained base. Validate sizes, references, dependency closure, permissions and source terms.
Compare base, current selection and proposal by property and valid interval.

Split overlapping intervals at change boundaries. Preserve both observations when selection requires a reviewer.
Detect discontinuities in adjacent networks. Absence from partial coverage cannot retire an object.

Orion supplies generic validation and dependency traversal. Resolution produces a review report, contribution receipts, attribution and audience-specific output manifests.
Check the durable parent again at publication. A stale proposal returns to comparison.

**Exit.** Pass 011.1–2 and repeat the entire two-district run from a clean store. A second delivery produces no duplicate revision.
**Recovery.** Retain the old root on rejection. Roll back a published bundle by selecting an approved predecessor in a new revision.

## Two-district acceptance run

Use one synthetic dataset throughout. Retain an ordinary local project and the unmodified Chepstow scene as independent controls.
No geographic download, distributed scheduler or live contributor is required.

| Step | Controlled action | Required observation |
|---|---|---|
| 1 · Identify | Give both districts local handle 42. Link two distinct objects with one shared pipe. | Different persistent IDs survive migration, reload and reversed import order. Both districts refer to the same pipe. |
| 2 · Interpret | Record one surveyed elevation, a later route correction and a manually pinned valve setting. | Preserve the two sources, dates, rights, selection rationale and manual setting. A historic query returns the earlier interpretation. |
| 3 · Transfer | Supply 1 m³/s from time zero until an instantaneous outage at 0.5 s. Finish at 1 s. | Source loses 0.5 m³. Destination gains 0.5 m³. One outage event occurs. No passive flow, leakage or supply limit applies. |
| 4 · Account | Use a scripted power trace and declared losses. Compare all entries over the same interval. | Both water stocks and the shared interface balance. Delivered energy equals useful work, losses and change in stored energy. |
| 5 · Fail | Remove the receiving partition without a substitute. Separately inject failed convergence after staging. | No advancement, publication or external effect. Report missing coverage or convergence failure. Retain the last committed revision. |
| 6 · Replay | Restore the receiver and retry. Repeat from a midpoint checkpoint with supported worker counts and reversed import order. | Exactly one transfer. Match discrete events and bounded continuous state. Change one intervention and identify the first divergence. |
| 7 · Revise | Replace only the elevation source. Compare an incremental rebuild with a clean one. | Invalidate dependent claims, retain unrelated evidence and flag the manual override for review. Historical queries still succeed. |
| 8 · Publish | Replay identical and altered submissions under the same contribution ID. Restrict one parent source. | Identical payload is idempotent. Different payload conflicts. Hold restricted derivatives and produce an attribution list for cleared outputs. |

**Proposed numerical controls.** Use exact integer microlitres and joules for this scripted fixture.
The water transfer equals 500,000,000 microlitres. Require zero residual in each exact account.

For an independent energy example, deliver 1,000 W for 0.5 s and zero thereafter.
Allocate 400 J to useful work and 100 J to losses with no storage change.
These are proposed synthetic inputs. They do not measure pump efficiency or define future production tolerances.

For a store, subtract opening stock and integrated inflow from closing stock. Add integrated outflow and accounted losses.
Check both sides of each exchange separately. Two correct local balances can conceal an inconsistent interface.

For a future floating-point profile, fix the unit, reference magnitude, norm, duration and tolerances before the run.
Use the existing absolute floor plus relative allowance. Reject non-finite results.

**Evidence bundle.** Save the immutable parent and result IDs, source selections, versions, ordered events, ownership epochs, snapshots and input log.
Include interface entries, residuals, first divergence, conflict decisions, rights status and affected claim IDs.
Keep failed runs alongside the successful retry. Record load time, peak memory, interval time, queue depth and missed deadlines by workload.
Do not infer a global performance ceiling from the two districts.

## Restart decisions

| Decision | Earliest review | Evidence needed |
|---|---|---|
| Share a migrated development baseline | After D | Stable remapping, stale-edit rejection, unknown-field retention and rollback demonstrated on copies. |
| Expand long-lived regional data | After I | A–G complete. The coupled fixture survives outage, missing endpoint, retry and replay. Confirm the data and claim contracts first. |
| Reconsider physics work | After J and explicit approval | Reconcile both roadmaps, prove the coupled boundary and review open assumptions. No automatic restart. |
| Accept external regional contributions | After K and maintainer approval | Idempotent merge, revision conflict handling, licensed output selection, reproducible evidence and rollback. |

**Retain existing work.** Keep the [physics programme](../../plans/2026-12-26-world-physics/PLAN.md) unchanged during this review.
Its historical baseline predates the 21 implemented Orion additions. Do not count those additions again.
Keep Orion `R17` retired and `R329–338` unassigned. Reserve the remaining 181 Orion and 60 Resolution additions already planned.
If separate architecture requirements are needed, check for new allocations above Orion `R530` and Resolution `R410` before reserving IDs.

| Existing work | Reconciliation before future implementation |
|---|---|
| Orion phases 001–002 | Reuse quantities, local clock, constant catalogue and reference tests. Add kind, frame, evidence and scheduling contracts around them. |
| Orion phase 003 | Compare `R339–358` and `R522–526` with H and J. Keep one exchange and rollback contract. Record any scope amendment before coding. |
| Orion phase 016 | Reconcile `R527–530` with I. Reuse one event log, checkpoint format and divergence record. |
| Resolution phases 017 onward | Reconcile `R351–358` with E–G. Preserve legacy batching and review amendments to the active host and town requirements. |
| Later diagnostics | Reuse the claim and publication records for Resolution `R403–410`. Do not equate test success with survey accuracy. |

**Defer.** Planetary storage selection, distributed scheduling, native binary compatibility, a new renderer and mass conversion of existing behaviours can wait.
Keep the first implementation local with a controlled writer protocol. Revisit distribution after measuring working set, conflict frequency and replay cost.

## Delivery discipline

1. Review each proposed decision with its accountable maintainer. Record the accepted revision, decision date, owner and follow-up work separately.
2. Before each package, map existing requirements to retained, amended or new behaviour. Review the exact proposed changes and compatibility policy with the user.
3. Start the implementation in the owning model. Update allocation, verification objective, normative reference, trace, architecture clause and proof assumptions together.
4. Reproduce failure with synthetic cases, then test rejection, retry and unchanged controls. Keep the editor, control protocol and player consistent.
5. Keep the existing dependency direction. Add module directories to Orion’s `ModuleDagSpec` before use. Preserve Orion’s single accountable host rule and Resolution’s shared allocations.
6. Require a separate mathematical obligation for each requirement. Add transition or bounded checks for stateful work. Keep symbol budgets and trusted-file exclusions under review.

Run the owning project’s checks from its root. Start with the [Orion policy](../../../AGENTS.md) and [Resolution policy](../../../../Resolution/AGENTS.md).
Use the respective [Orion profile](../../../vanguard.toml) and [Resolution profile](../../../../Resolution/vanguard.toml).
Keep the same standards, hooks and coverage floors. Store a report with each substantive commit.

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset headless
cmake --build --preset dev --target check-format api trace check-source verify_all
git hook run pre-commit
git hook run pre-push
```

Run Orion’s full test matrix and module checks. Run Resolution’s asset, runtime hash and mandatory release checks.
Confirm the optional syntax and requirements tests before recording a pass.
Distinguish software rendering, hardware rendering and sanitiser evidence.
Never publish an unknown, stale or timed-out result as a successful check.
