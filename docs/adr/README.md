# Architecture decision register · revision 1

This index records the [approved phases](../reports/commits/2026-12-26-architecture-a.md) of 26 December 2026.
Jonathan Noble reviews all twelve decisions. Each linked phase report defines the approved scope for that row.
The [acceptance audit](../reports/commits/2026-12-27-adr-closure.md) records both numbered tests for each decision.
The [phase L report](../reports/commits/2026-12-27-architecture-l.md) records later evidence.
Approval of a phase does not authorise external publication, migration of the live scene or a physics restart.

The source proposal is `Orion-Resolution-ADRs.md` dated 26 December 2026.
Its `SHA-256` digest is `6de217a8a121c47c578be65ed5b24c09894a75b9578e31d746b9dc1d3abe0324`.
Resolution pins this index and the approval reports by content. Preserve each accepted scope.
For a replacement, link the prior and new records in a new revision. This revision has no replacements.

| Decision | Phase and scope | Test evidence | Remaining implementation issue |
|---|---|---|---|
| 001 | [E · Frames and precision](../reports/commits/2026-12-26-architecture-e.md) | `RigidFrames` and `SurveyFrames` | Compare adjacent live tiles. |
| 002 | [D · Persistent objects and relations](../reports/commits/2026-12-26-architecture-d.md) | `PersistentObjects` and `ObjectRelations` | Resolve splits on a private copy. |
| 003 | [E · Quantity kinds](../reports/commits/2026-12-26-architecture-e.md) and [G · Fields](../reports/commits/2026-12-26-architecture-g.md) | `QuantityKinds` and `PinnedFields` | Define field and profile precedence. |
| 004 | [F · Clocks and history](../reports/commits/2026-12-26-architecture-f.md) | `ExactSchedule` and `KnowledgeHistory` | Persist both time cuts. |
| 005 | [G · Evidence and selection](../reports/commits/2026-12-26-architecture-g.md) | `DistrictRebuild` and `AssertionOrigins` | Trace scene values to source rights. |
| 006 | [H · Exchanges](../reports/commits/2026-12-26-architecture-h.md) | `ExchangeAdmission` and `PumpRecovery` | Isolate external effects. |
| 007 | [I · Partition authority](../reports/commits/2026-12-26-architecture-i.md) | `DistrictResidency` and `DistrictHandover` | Recover after process loss. |
| 008 | [C · Publication](../reports/commits/2026-12-26-architecture-c.md) and [D · Migration](../reports/commits/2026-12-26-architecture-d.md) | `ProjectMigration` and `PublicationOutcome` | Rehearse restoration on a survey copy. |
| 009 | [I · Replay](../reports/commits/2026-12-26-architecture-i.md) | `DistrictReplay` | Restore a checkpoint without prefix execution. |
| 010 | [J · Claim composition](../reports/commits/2026-12-26-architecture-j.md) | `AccountComposition` and `WaterClaims` | Establish independent observations. |
| 011 | [K · Local review](../reports/commits/2026-12-26-architecture-k.md) | `BoundaryAgreement` and `LocalReview` | Authenticate contributors. |
| 012 | [B · Host boundaries](../reports/commits/2026-12-26-architecture-b.md) | `PackageAdmission` and `SurveyCapabilities` | Repeat for each new extension. |
