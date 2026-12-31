# Verification boundary

## Proof controls

The SMT driver checks soundness, a concrete witness, a discriminating mutation and mutation feasibility.
A relaxed guard tests the boundary of an assumption. It does not prove behaviour outside the original domain.
For an unconditional identity, include a valid limiting case or use a faulty calculation that agrees on some inputs.
Reject unknown results, orphan proofs and vacuous controls.

TLC must visit at least two distinct states. History exhaustion assumes that only undo and stuttering remain, with weak fairness for undo. It does not assume that users always undo.

### Local verification caches

Use only trusted local build directories. Vanguard checks the toolchain lock and audits proof hygiene before it reuses a passing proof. The cache key covers the lock, relevant proof settings and recognised proof inputs. Orion uses standalone Z3 modules, TLC specifications with standard modules and ESBMC harnesses with quoted local includes. Review input discovery before adding generated inputs, indirect Python imports or other dependencies. Use the [fresh verification command](../CONTRIBUTING.md#incremental-verification) after such changes or a verifier upgrade.

The push can reuse a passing matrix with matching provenance. This check does not establish that a binary matches the current CMake options. Build the intended configuration first. The standards scan runs on every push. The `R19` runtime checks cover the push policy, a changed archive and a changed secondary source. Its SMT proof covers documentation only.

Keep Vanguard's coverage and sanitiser build caches off at revision `929e0ef`. A link command can stay the same when the contents of an archive change. A single Clang dependency file can omit the other sources of a fuzz target. The compiler launcher limits optional cache use to individual objects and hashes the compiler and preprocessed input.

## What the matrix establishes

Each requirement has one machine-checked property in its SysML `proofScope`. The [Z3 modules](smt/) encode those properties manually. A verified row applies to that scope. The solver checks the model under the listed `domain` assumptions. It does not derive the equations from the implementation or verify every clause of the natural-language requirement.

Unless explicit, integers have no overflow and real arithmetic has no floating-point error. Check the source and the runtime suite when modifying a rule or its assumptions.

`R01` assumes decreasing ranks on existing parent paths. `R04` treats time as exact real seconds. Callback tests check the manual flag separately.

`R08` covers distinct depths and abstract visibility. Its stream model assumes 64 bytes per packed vertex and 12 bytes for the largest separate attribute. The implementation uses the actual type sizes and divides before it multiplies. This bound does not guarantee device allocation or driver correctness. `R10` assumes two real inputs in the signed unit interval and checks saturation of their sum.

`R556` checks the order and bounds of the green channel multiplier at fixed strength outside the filtered band transitions. `R557` checks the nearest identifier for two covered samples with distinct positive reversed depths and independent ink opacities. Neither proof models the graphics driver, fragment derivatives or the contour filter. [Render tests](../tests/GraphicsLightingTests.cpp) check the shader output and picking.

[Device tests](../tests/GraphicsTests.cpp) check byte alignment, block boundaries and recovery after an incomplete sample. `R19` models documentation sets with 32 bits. `R40` checks continuity at eight symbolic sample stations. `R65` assumes a valid interior span sample. Other geometry proofs use local intervals, sections or samples.

They do not certify a complete survey. Runtime tests check actual parsing, mesh construction, callbacks, host behaviour and rendering.

`R558` proves length preservation for one planar rotation with a unit sine and cosine pair. `R559` checks a scalar hinge interval. `R560` checks the attainable radius for two positive lengths before angular constraints. `R561` checks a common coordinate under four non-negative influences with positive total weight.

`R562` assumes the minimum axis distance is known. It checks the sign of the surface gap for non-negative radii. `R563` checks that two disjoint closed intervals cannot share a coordinate. `R564` checks the minimum of two gaps with a common margin. `R565` checks the selection of one coordinate from the previous pose or the candidate after the position and clearance tests.

`R566` assumes positive real volumes. It proves the scale and product for one axis. It assumes that the volume changes in proportion to this scale. The [arm tests](../projects/ArmStudy/StudyTests.cpp) check the mesh volume, paired edges, shared positions, garment clearance and contact at selected poses. These checks do not prove local volume conservation or continuous collision detection. The `R561` proof does not model the dual quaternion blend.

`R567` assumes positive real path lengths, radius and scale. It assumes that the squared scale times the current length equals the rest length. It proves that a cylinder retains its volume under this change. The common factor of pi cancels. The proof excludes floating point error, the joint transforms, tendon routing, tapered profiles and tissue mechanics.

The [path tests](../tests/CoreSkeletonTests.cpp) check the transformed points, scale and invalid inputs. The [study tests](../projects/ArmStudy/StudyTests.cpp) check the radioulnar axis, bone clearance, hand motion and muscle response at selected poses.

`R568` assumes a positive influence distance and unit alignment of the surface direction with the section. It proves that the scalar lift decreases as the gap increases inside the influence region. It proves zero lift at and beyond the boundary. It excludes section placement, spatial rejection, elliptical projection and interactions between muscles.

`R569` assumes a common projection axis and four ordered support bounds. It proves separation of convex combinations of the two pairs of bounds. This covers the projection of triangles between the end sections. It does not prove the numerical search for an axis. A conservative contact can include two separate surfaces.

`R570` assumes a positive elastic modulus and compressive strains between zero and one. The linear law gives zero pressure at zero strain. Pressure increases with strain. This proof excludes equilibrium, convergence, the accuracy of the material parameters and continuous motion between poses.

`R571` assumes a non-negative distance to the contact plane, a target between zero and that distance, and a blend in the closed unit interval. The scalar adjustment stays between the target and the original distance. The proof excludes frame construction, material response, rounding and interactions between triangles. The [fold tests](../projects/ArmStudy/PressureTests.cpp) measure actual triangle separation at selected positions and check the return to an open pose.

`R572` proves bounds and monotonicity for a linear spring with positive stiffness and thickness. The proof assumes two ordered non-negative gaps. `R573` proves the scalar bound on shear magnitude with non-negative pressure, coefficient and trial magnitude. Both proofs use exact real arithmetic. They exclude ray selection, surface winding, history transfer, vector rounding, integration and the manual control law.

The [contact tests](../tests/CoreTissueTests.cpp) use translated surfaces with known stress, force and moment. The [arm tests](../projects/ArmStudy/PressureTests.cpp) compare a sample with an independent ray calculation and check the effect on hand travel.

For the [right leg study](../projects/LegStudy/README.md), `R574` proves a scalar clamp relative to a bind angle within a non-empty interval. The absolute angle stays within both limits. A request inside the interval retains its value. `R575` proves length preservation for a planar rotation with a unit sine and cosine pair. `R576` compares cross sections of two cylinders with equal positive volume and different lengths. `R577` proves equality of two equivalent expressions for a weighted coordinate with a common displacement.

These proofs use exact real arithmetic. They exclude the quaternion implementation, mesh topology, contact, physiological accuracy and the volume of each rendered muscle. The [leg tests](../projects/LegStudy/StudyTests.cpp) check the controls, joint frames, visible tissue displacement and connectivity of the posed skin. They measure the hallux from surface landmarks and test the forefoot for transverse crossings at sample angles. They do not prove clearance between samples.

`R578` uses real numbers for source coverage and layer opacity in the closed unit interval. Their product stays between zero and the original coverage. Full opacity preserves the original value. `R579` models six Boolean visibility switches and a valid selection. A second toggle of the same switch restores its original state. Other switches keep their values.

These proofs exclude floating point rounding, keyboard events, mesh classification and rasterisation. The [core tests](../tests/CoreAnatomyTests.cpp) check input validation and immutable mesh data. The [study tests](../projects/LegStudy/LayerTests.cpp) check the controls, the atlas layers and the pose after a hidden layer returns. The rendering test compares pixels where the iliotibial tract covers muscle.

`R580` bounds one coordinate of a weighted attachment and checks both end weights. `R581` checks a scalar normal correction for gaps from −1 m to 1 m. `R582` bounds the squared distance on a tangent segment with a positive radius and segment length. `R583` checks the invariance of a local offset under a common translation. `R584` checks that a change to the deep layer preserves superficial coverage.

`R585` models dependency and change masks. `R586` assumes a deterministic query on immutable geometry at an exact sample coordinate. `R587` models the completion and failure counts before publication. `R588` checks a scalar blend of equal contributions. `R589` counts final ticks in a batch of one to eight. `R590` relates an integer completion count to a duration in nanoseconds.

These obligations exclude floating-point errors, graphics drivers, scheduling, resource lifetimes and measured frame rates. The [runtime checks](../projects/LegStudy/PerformanceTests.cpp) compare snapshots and rendered bytes, test input and failure handling, and measure completed frames. Only the dedicated Release target on the reference hardware supplies performance evidence.

These obligations use exact real or Boolean arithmetic. They exclude the triangle search, contact convergence, rotation limits, the choice of anatomical sites and the generation of tangent points. The [attachment tests](../tests/CoreAttachmentTests.cpp) check the geometric operations. The [hip tests](../projects/LegStudy/HipTests.cpp) cover sampled poses, the bony stop and the common boundary of the muscle and tendon. They do not establish clearance at all combinations of joint angles or between frames.

The [core tests](../tests/CoreTissueTests.cpp) cover swept sections, material response, recovery and invalid geometry. The [arm tests](../projects/ArmStudy/PressureTests.cpp) check separate triangle sets, the attachment centres, motion and the pressure display. The study uses a geometric estimate of stress. It does not predict forces in human tissue.

The [study tests](../projects/ArmStudy/StudyTests.cpp) translate a muscle at constant length. They also compare skin lift with distance to rendered muscle vertices in three forearm poses. The weighted volume correction assumes a closed oriented mesh with positive response to axial expansion. The tests check the final volume and finger positions. These checks do not establish an anatomical fit to an individual person.

[Collision tests](../tests/CoreCollisionTests.cpp) exercise segment distance, triangle intersection, joint transforms, wrist limits and the search for a clear pose. The proofs do not establish the accuracy of the capsules, the completeness of the search or clearance between simulation ticks.

The proofs use real arithmetic. They do not model floating-point error, quaternion composition, mesh intersections or the appearance of a pose. [Core tests](../tests/CoreSkeletonTests.cpp) exercise the implementation. [Player tests](../projects/PuttingChallenge/PlaybackTests.cpp) measure real attachments and stance.

## Additional transition checks

`R02` checks depth limits and redo invalidation after a changed commit.
ESBMC calls the production eviction predicate. Z3 and TLC check abstract history counters.
The negative run must violate `VANGUARD_VACUITY_PROBE` when a commit reaches depth 64. A failure elsewhere cannot satisfy this check.
Gesture grouping, snapshot contents, saved state and container operations depend on runtime tests.

## File audit

The file audit covers engine, hosts, extensions, examples and tools.
Tests and the separate Courageous demonstration remain outside engine implementation scope.

- TCB_FILE: `tools/SdlControl.cpp` is an independent SDL driver diagnostic.

## Utility simulation and inspection

Vanguard compares the nine `UtilityBlockCodes` ordinals in the model with `UtilityBlock` in [Hydraulics.h](../include/orion/Hydraulics.h). This checks the numeric mapping. Behavioural tests check which condition is reported during a step.

`R68` and `R69` model explicit identities and unresolved ports. `R70` checks the sign of endpoint rise. `R71` checks cancellation of a single internal transfer with external input, delivery, leakage and discharge using bounded integer volumes. Runtime tests cover integer limits, staged rejection, topology and geometric measurement. `R87` checks restoration of initial stock. Tests use two `R04` sessions with equal inputs, without a graphical host or real utility data.

`R72`–`R77` use exact scalar heads, rates and per-step volumes. `R72` checks threshold equality, and `R73` doubles positive resistance at fixed head and effective rating. `R74` checks the nonpositive gradient gate, `R75` a single fill, `R76` pump bounds and `R77` invalid openings. These checks assume valid input profiles. The runtime tests cover signed transfers, grant ordering, finite precision and session isolation. They do not establish a steady-state solution or physical accuracy.

`R78` assumes remaining feed, product space and an integral per-step limit. `R79` checks one source, conversion and receiving class. `R80` checks two ordered inlets sharing one half-metre square and a common receiving budget with exact depth and integral grants. The runtime guard limits snapshot rounding to half a microlitre per changed cell. `R81` checks a full-receiver predicate and two sequential outlet capacities.

Tests cover the actual scheduling order, reverse transfers, snapshot isolation and moving grid. The proofs do not establish aggregate floating-point accuracy over time, source data quality, chemistry or the suitability of any project profile.

`R82` checks one capped debit and repair with no subsequent input using unbounded integers. `R83` checks a single rated device with manual and current supply permissions after missed ticks. `R84` checks a direct route and a two-edge bypass with one source. These proofs assume the supplied control values. Runtime tests cover cumulative counter overflow, rollback, shared port budgets, power restoration and directed traversal. The proofs do not establish arbitrary graph traversal or electrical network behaviour.

`R85` compares two exact centreline elevations at a common surface. It assumes positive depths and leaves floating-point projection, picking, collision independence and renderer state to the graphics tests. `R86` checks that a read without a commit preserves the step counter. It assumes an integer step and does not prove C++ ownership, units or the classification of constraints. Runtime tests exercise retained snapshots, invalid reads, rejected controls, pressure, discharge, loss and Play restart.

## Utility generation

`R88` assumes evidence flags, `R89` a two-level ancestor and `R90` positive unit scaling. `R91` checks exact inclusive bounds. `R92` checks a reserved key and `R93` a deterministic tie. `R94` assumes an independently evaluated digest mismatch. `R95` checks a missing endpoint and `R96` a failed publication.

[Generation tests](../tests/GenerationTests.cpp) exercise the actual traversal, files and graph. The proofs do not establish source accuracy, licensing, numerical calibration, library digest correctness or crash durability.

## Demand and routing

`R97` assumes repeated identical demand. `R98` bounds a connected and a disconnected amount. `R99` uses two equal weights with odd demand. `R100` assumes a paused nonzero slot and carry. `R101` checks different levels and `R102` a forbidden footprint alone.

`R103` compares two costs with one exclusion. `R104` compares two integer key ranks at equal cost. `R105` assumes a reachable fallback and `R106` a nonempty served subset. These symbolic cases do not prove general shortest paths, arbitrary cycle lengths, numerical accuracy or geographic validity. [Routing tests](../tests/RoutingTests.cpp) exercise the C++ arithmetic, graph search and greedy capacity decisions.

## Supply design

`R107` assumes an unauthorised positive offer and `R108` a binding space limit. `R109` compares two prescribed route losses and `R110` checks the upper endpoint. `R111` uses a single deficit and reserve. `R112` checks endpoint deficits separated by sufficient refill. `R113` compares two positive areas at fixed flow and `R114` assumes a fixed measurement.

`R115` uses exact gain and `R116` excludes disabled reverse traversal. `R117` assumes an active backup and `R118` an already isolated consumer. These local checks leave full graph reachability, numerical representation, overflow, cyclic sizing and command rollback to [behavioural tests](../tests/SupplyTests.cpp). They establish neither source authority nor the accuracy of real hydraulic predictions.

## Sewer design

`R119` assumes a constant positive diameter and crown cover. `R120` uses one positive run and grade. `R121` compares two distinct tributaries and `R122` two binding capacities. `R123` assumes a running pump inside the hysteresis band. `R124` checks a power interruption with available stock.

`R125` uses positive static lift below gain and `R126` a receiving space limit. `R127` assumes different classes without a converter. `R128` treats an ideal plan crossing with a prescribed vertical gap. These local properties leave rounding, traversal, arbitrary geometry, session rollback and device interaction to the [sewer tests](../tests/orion/wastewater/SewerTests.cpp). They cannot establish actual pipe locations, suitability of project criteria or full hydraulic performance.

## Surface drainage

`R129` assumes a blocked exit. `R130` orders two reachable terminals with ordered IDs. `R131` checks a unit pulse and `R132` checks two positive fixed-point contributions. `R133` bounds two grants and `R134` uses a shared stock after the first debit. `R135` equates a store debit with a surface credit.

`R136` bounds capture by opening stock before a positive return. `R137` updates a different array index and `R138` balances one export. These ideal integer, array and real properties do not prove graph search, finite arithmetic, device sequencing, survey interpretation or flood prediction. [Drainage tests](../tests/orion/wastewater/DrainageTests.cpp) exercise the implementation and rollback paths.

## Continuous water operation

`R139`–`R140` assume empty or full buffers. `R141`–`R142` bound a shared release and count one diversion. `R143`–`R144` model a repeating slot and a failed device. `R145`–`R146` partition one delivery and reject a full receiver. `R147`–`R148` check transfer cancellation and one signed limit.

`R149`–`R150` model a paused step and rollback. These local properties do not prove session composition, runtime cost, project policy or physical accuracy. [Operation tests](../tests/OperationTests.cpp) exercise the integrated dispatcher.

## Water validation and inspection

`R151`–`R152` assume ideal parallel paths and one signed storage change. `R153`–`R154` check a breached tolerance, repeated residuals and rollback of one failed trial. `R153` represents the complete effective head vector by one symbolic key and assumes fixed controls, opening stock and deterministic dispatch. It makes no claim about convergence. `R155`–`R156` check one positive shortfall and an absent limit.

`R157`–`R158` check a memory breach and the nearest-rank percentile bound. `R159`–`R160` check independent visibility and distinct picks. `R161`–`R162` assume a known parent identity and distinct session keys. These local obligations do not prove convergence, graph connectivity, source truth, benchmark repeatability or display correctness. [Validation tests](../tests/ValidationTests.cpp) exercise the implementation.

`R163`–`R170` assume the parent, permission, reservation, publication, field identity, lineage, connection and fluid predicates supplied to their respective gates. `R171` checks a count partition and `R172` the signed upper boundary. [Assembly tests](../tests/AssemblyTests.cpp) exercise concrete payloads, graph construction and rollback. Project adapters are trusted to interpret pinned bytes faithfully, declare the interval and supply independent policies. These proofs establish neither adapter correctness nor hydraulic feasibility.

`R173`–`R174` assume boundary eligibility and an explicit conversion gate. `R175`–`R176` check one duplicate load and a two-slot peak bound. `R177`–`R178` cover opening space and a strict cycle deficit. `R179`–`R180` check the upper limit and equality at the lower bound. `R181`–`R182` cover a capped alternate feed and restoration of opening stock.

These local claims leave graph identity, input authority, pressure convergence and physical feasibility to separate checks. [Distribution tests](../tests/DistributionTests.cpp) exercise the implementation.

`R183`–`R184` check an acyclicity gate and a settlement limit. `R185`–`R186` cover incompatible fixed inverts and unresolved clearance. `R187`–`R188` check exact gain and a missing power signal. `R189`–`R190` check reservation and dispatch partitions. `R191`–`R192` check retention on rejection and a bounded overflow split.

The [collection tests](../tests/orion/wastewater/CollectionTests.cpp) exercise search, wall geometry, controls, shared capacity and rollback. The obligations assume exact integer arithmetic and supplied predicates. They establish neither corridor suitability nor hydraulic travel times, source accuracy or authority to discharge.

`R193`–`R194` check a two-layer area partition and a barrier predicate on a declared edge. They assume disjoint footprint pieces, valid levels and correct project masks. `R195`–`R196` check exclusive source selection and exact fixed-point splitting. `R197`–`R198` cover receiver eligibility and two grants sharing finite budgets. `R199`–`R200` check delayed return accounting and the full or inactive case.

`R201`–`R202` cancel a paired capture and the storage boundary between two intervals. These integer abstractions assume valid nonnegative quantities. The [storm tests](../tests/orion/wastewater/StormTests.cpp) exercise actual device order, class separation, remapping, checked arithmetic and transaction rollback. The proofs do not establish the accuracy of geographic clipping, observed depths, pipe capacity or inferred connections.

`R203`–`R204` check recipe permission and the intersection of three equipment interlocks. `R205`–`R206` bound a grant by opening space and prevent spending new product. `R207` partitions a scaled delivery into consumption and one return destination, with a remainder in ten-thousandths. `R208` covers expiry. `R209`–`R210` require permission and bound two competing outlet grants.

`R211` cancels one internal conversion and one accepted return with the queue in stock. `R212` holds carry and clock fixed on rejection. `R145` describes the connected case. `R147` covers one transfer. The integer models assume nonnegative valid stock and shares.

The [works tests](../tests/WorksTests.cpp) exercise class matching, real dispatch order, signed limits and rollback of weather, service and receiver state. These checks establish no site eligibility, treatment efficacy or legal discharge permission.

`R213`–`R214` assume independent hash and binding predicates. `R215`–`R216` model failed replacement and detachment with retained identities. `R217`–`R218` cover a paused clock and resetting stock, ticks and pending water. `R219` excludes original observations from simulated readings. `R220` guards a reading by run, session and tick.

`R221`–`R222` require ancestor eligibility and unchanged content. These abstractions assume complete parent declarations, accurate grants, trusted profile decoders, unique session keys and correct digest comparisons. The [publication tests](../tests/OperatingBundleTests.cpp) exercise actual byte boundaries, device references, reader lifetimes and graph traversal. They cannot certify a project's redistribution rights.

## Regional acceptance

`R223`–`R224` model conflict exclusion and committed horizon equality. `R225`–`R226` cover failure precedence and inclusive pressure boundaries. `R227` rejects cancellation of opposite class errors. `R228` requires continuous inventory across complete periods. `R229`–`R230` check distinct process identities and the integer nearest-rank rule.

`R231`–`R232` check candidate identity and mandatory completeness. The [promotion map](../ARCHITECTURE.md#verification-map) covers `U01`–`U73`.

These scoped obligations assume a complete service register, independent stock measurements, accurate trial metadata and trusted report pins. They cannot establish the accuracy of a source, reproducibility of project callbacks, process isolation or field performance. The [runtime tests](../tests/AcceptanceTests.cpp) exercise actual replay, child processes, stale evidence and exact integer reconciliation on synthetic inputs. Regional commissioning requires project measurements.

## Demand completion

`R233`–`R242` assume canonical identities, nonnegative integer volumes, correct source declarations and stated weight bounds. The Z3 checks cover omitted unknowns, excess totals, missing direct observation, missing ancestry and ordered bounds. They also check profile mismatch, odd remainders, zero weights, quotient-remainder reconstruction and paused carry. [Demand tests](../tests/DemandTests.cpp) exercise actual selection, conflicts, checked arithmetic, tie ordering and daily playback. Neither the symbolic examples nor synthetic tests establish survey accuracy, realistic demand estimates or project coverage.

## Potable network balancing

`R243`–`R252` assume explicit permissions, integer volumes and costs, positive loop costs, declared observation classes and supplied limits. The obligations check denial of an unauthorised grant, retained budget, cost comparisons, coincident loads, capacity, iteration and pressure bounds, depleted storage and closed reverse flow. Graph traversal, stock conservation across retries, hydraulic convergence and the completeness of a project’s candidate list require separate evidence. [Synthetic tests](../tests/PotableTests.cpp) exercise these interfaces without certifying a real supply.

## Foul network completion

`R253`–`R262` assume valid units, declared sanitary classes, stable identities, measured constraints and externally supplied permissions and intake limits. The scalar obligations cover partial grants, integer remainder, cover, wall gaps, lift gain, well thresholds, shared capacity, receipts, blocked flow and finite surface room. They do not prove the submitted route set complete, validate external acknowledgements or certify a real sewer. [Behavioural tests](../tests/orion/wastewater/FoulTests.cpp) exercise topology, the potable interface, replay and atomic retries. Callers must supply consecutive committed frames from one trusted supply session and coordinate external transactions.

## Surface integration

`R263`–`R272` assume registered integer coordinates, explicit classes, stable device IDs, trusted source revisions and supplied nonnegative depths. The scalar obligations check coverage gaps, overlap subtraction, retained or blocked flow, capture shares, combined permission, full store rejection, return ordering, recession and fractional carry. [Synthetic tests](../tests/orion/wastewater/SurfaceTests.cpp) separately exercise directed routing over flats, tile changes, shared reservations and closed exits. These proofs and tests do not establish real tile survey accuracy or project footprint approximations. They also omit physical flood travel times and town-scale performance.

## Treatment and outlet sizing

`R273`–`R282` cover scalar examples for minimum area, equal-cost ordering, duty rounding, insufficient ratings and inventory growth. They also check two-cycle accumulation, denied releases, shared quotas, conversion conservation and duplicate rejection. They assume validated identities, aligned intervals, nonnegative volumes and supplied policies. [Tests](../tests/orion/wastewater/TreatmentTests.cpp) exercise finite arithmetic, receipt reconciliation, stock limits, fractional carries and retry. Neither the proofs nor the tests establish real plant suitability, discharge authority, indefinite feasibility or atomic publication across sessions.

## Continuous publication

`R283`–`R292` cover scalar examples of revision disagreement, exclusive ownership, ancestor clearance, stale parent pins and rollback. They also check single intake posting, session separation, replacement failure and restart isolation. `R292` models a serialised poll or restart with one pending slot and distinct session keys. Worker readiness and success are inputs. The [integration tests](../tests/ContinuityTests.cpp) exercise actual sessions, byte validation, deferred publication and restart during pending work. The model assumes independent trusted pins, a deterministic project decoder for the declared revisions, complete dependency declarations, correct permissions and serialised access per writer.

The digest identifies the inputs and declared processing versions. These checks do not prove decoder correctness, legal rights, thread safety, hydraulic fidelity or regional performance.

## Regional commissioning

`R293`–`R302` check scalar intervention, recovery, split, ranking, horizon, conservation, identity, threshold, completeness and verdict properties. Each [obligation](smt/) uses counterexample, witness and mutant queries under its stated integer assumptions. [Synthetic tests](../tests/CommissioningTests.cpp) exercise actual sessions, short paired dispatch and isolated child trials. Trust the project decoder, observation identity and units, measured predictions, complete service inventory, independent report pins, benchmark callbacks and host counters. A pinned report establishes byte identity only. These checks establish neither regional endurance nor hydraulic calibration, real-world accuracy, machine capacity or redistribution rights.

## Regional wastewater transfer

`R303`–`R314` check bounded scalar examples for inlet exclusivity, documentary separation, opening dispatch, priority, deadlines, space, imports, settlement, pin count, rollback, conservation and outage retention. They assume typed integer volumes, a common tick and validated references. Graph traversal, real equipment behaviour, evidence quality, complete transaction safety and replay remain outside the symbolic proofs. The [transfer tests](../tests/TransferTests.cpp) exercise those code paths, including the `R299` workload count for wells, main inventories, arcs and deliveries. They use fictional inputs. They provide no evidence of real station locations, pumping rates, travel times or regional endurance.

`R315`–`R318` model exact integer timing, independent component sums, rollback after partial progress and a dry store with no outgoing flow. The [runtime tests](../tests/ContinuityTests.cpp) exercise actual dispatch and worker failures. The obligations assume correct service bindings and serialised owner calls. They cannot establish scheduling latency, race freedom or equivalence for all hydraulic graphs.

## Physical quantities and session profiles

- **`R319`** Each signed exponent survives a seven-axis projection and replacement of its own coordinate.
- **`R320`** An accepted sum has the same exponent on every input axis.
- **`R321`** Division by the second factor recovers the first exponent after multiplication.
- **`R322`** The difference of two Celsius points equals their difference in kelvins.
- **`R323`** Only the measured entry has positive uncertainty in the eight-entry catalogue.
- **`R324`** A fresh session keeps the selected value when the next selection changes.
- **`R325`** Downward Earth acceleration reduces vertical speed by 981 centimetres per second in one second.
- **`R326`** An invalid humidity or unit leaves the selected profile identifier unchanged.
- **`R327`** Every interior event lies strictly between consecutive tick boundaries.
- **`R328`** A missing selection returns the Earth identity independent of the previous session.

The arithmetic proofs use integers and rational numbers. Products use an arbitrary coordinate.
The catalogue proof assumes the order of the eight entries. Runtime tests check numerical values and the sources.

The session model assumes a fair stop for active sessions. It distinguishes Earth and one custom selection.
The bounded harness checks duplicate field detection for four fields and every valid mask.
These checks do not prove floating point precision, compiler behaviour or the accuracy of a local climate.

## Physical evidence and solver limits

- **`R511`** Distinct requirement numbers give distinct proof slots in the physical evidence register.
- **`R512`** Matching all seven powers excludes a mismatch on any axis.
- **`R513`** Equal debit and credit preserve the combined stock of two participants.
- **`R514`** An approved record has nonempty assumptions, approximation and proof boundary.
- **`R515`** The analytic integral of twice time at one second is independent of the trial result.
- **`R516`** The absolute scalar error bounds the signed deviation in both directions.
- **`R517`** Halving a positive step twice strictly reduces linear and quadratic errors.
- **`R518`** The combined limit admits equality and rejects each positive excess.
- **`R519`** A positive absolute tolerance gives a positive bound even at a zero reference.
- **`R520`** One invalid component prevents replacement of the complete state.
- **`R521`** At least four equal subdivisions of one unit keep each interval within one quarter.
  The bounded checker compares the production predicate with integer ceiling division for every unsigned count.
  The three minimum counts are 4, 8 and 16.
  Zero uses a separate branch to avoid division by zero.
  The negative probe must reject an unstable subdivision.


The proofs use exact real arithmetic, natural counts and a Boolean validity flag for each component.
The stock identity assumes one unit and two participants. It does not establish conservation for an entire world.
Proof slots use the numeric requirement suffix. Compiled tests check file paths and active suites.
The analytic reference and the positive coefficients of the error models are independent assumptions.

The reference for the time integral is the endpoint difference of the primitive t squared.
The spatial mean of the square on the unit interval is one third.
The bounded check exercises the production subdivision predicate for three refinement levels.
The transition model assumes fair resolution of a pending candidate.

Floating point rounding, data provenance and accuracy outside the declared fixtures remain empirical.
No solver can infer a stability limit for another equation from these fixtures.

## Authoring and package capabilities

`R531` models omission with an existing valid angle. `R533` checks exact endpoint values in degrees.
`R532` assumes two independent membership decisions and checks the admission predicate.
The runtime tests cover parsing, rounding, negotiation, undo, file protection and host launch.
Trust the linked application to register its installed capabilities accurately. This check does not authenticate a module or prevent concurrent file replacement.

## Local publication

`R534` models two writers in lock order with distinct successor identities. `R535` assumes atomic rename and models the final barrier.
`R536` checks state retention on conflict. The obligations assume stable directories, cooperating writers and correct system calls.
Process tests cover local Linux behaviour. They cannot establish persistence across power loss or exclusion of external writers.

## Persistent identity

`R537` assumes a valid high water mark. `R538` models two endpoints under a common positive translation.
The implementation checks individual keys and uses an explicit map for copies. `R539` models the publication conditions as binary variables.

The linked scene test checks the retained map and loss of the highest deleted key in version 1.
The proof assumes a valid map. It cannot recover unrecorded deletion history.

Tests check file contents and failed transitions. The proofs assume distinct allocations and reliable storage. They cannot reconstruct earlier deletions.

## Frames and quantity kinds

`R540` proves cancellation of a common translation on one real axis. It assumes a common frame and exact arithmetic.
[Spatial tests](../tests/CoreSpatialTests.cpp) check binary64 precision, rigid rotation, rates, graph rejection and camera offsets.
The caller supplies a consistent revision, epoch and motion for each moving frame. The graph does not infer a trajectory.

`R541` proves the reference offset for real pressures. It assumes compatible measurements at one instant.
Compile checks distinguish the kinds. Runtime tests check missing data and the range of absolute pressure.
The proof cannot verify a sensor or a physical pressure model.

## Scenario and historical time

`R542` assumes a positive common multiple of 300 units per second. It checks agreement between two exact periods over one second.
It does not prove integer range checks, event order or the accuracy of any solver.

`R543` checks the committed index for a binary decision on one tick.
The participant state must have independent value copies and a swap that cannot throw.
The callback must confine all effects to the candidate. Do not call the same schedule recursively.
[Tests](../tests/CoreScheduleTests.cpp) check refusal, replay, pause and control of the actual Play clock.

## Fields and evidence

`R544` checks one axis of two adjacent cells using exact integers.
The [tests](../tests/CoreFieldTests.cpp) cover registry replacement, local settings, time bounds and an uncovered location.
Providers must supply stable configuration and state names. The proof cannot certify coverage or the physical accuracy of any reading.

`R545` models two nonnegative ancestry markers with zero for historical inputs.
The proof checks that neither parent can supply a prediction to a historical result.
The regional importer must preserve the markers and check source identity. This proof does not authenticate the source.

## Transactional exchange

`R546` models a pair of candidate writers for one field in a common interval.
`R547` models one rejected attempt, a successful retry and a duplicate with the old opening time.
It assumes exact integer amounts, sufficient opening stock and a strictly later closing time.

The [group tests](../tests/CoreExchangeTests.cpp) check port validation, phase order, feedback, validity and rollback.
The caller supplies pure scripts with checked arithmetic and no hidden writes.
One thread owns the group. Effects are entries in a committed log. External delivery and process failure are outside this claim.

## Partition ownership and replay

`R548` assumes an unlisted subject. A provider declares coverage and supplies a fresh revision for each changed set.
`R549` models a serial handover below the maximum epoch. A single coordinator holds each authoritative record.

The service check assumes a stable index for the call. The proof models residence and scope as independent predicates.
The tests check the actual lookup, retry, epoch and queue. The caller must retain the selected destination and event time.

The [capacity evaluator](capacity.py) assumes a complete workload inventory and honest Linux resource counters.
The additional symbolic check covers two ordered loads and one inclusive upper limit.
The host tests cover throughput, invalid evidence and missing samples.
The [graphics check](graphics_inventory.py) compares entity properties without transient generation handles.
It does not compare pixels or certify a different driver.

`R550` checks that phase priority cannot move an input across a time boundary.
The second check models one publication under an expected parent and refuses a stale writer.
It assumes a single ordered revision chain. The [journal](checkpoints.py) tests durable local transactions separately.

The host supplies trusted inputs, stable effect names and a reliable local database.
The effect ledger covers committed intentions. It gives no delivery guarantee for a separate external service.

The schedule constructor requires the same plan and a whole tick.
Exchange recovery admits the first complete revision and validates the original ports, balances, queues and stream positions.
The host checks solver-specific fields and binds the programme and scripts to the execution.
The proof does not establish storage integrity, callback purity or progress after a crash.

The [runtime tests](../tests/CoreResidencyTests.cpp) exercise other key components, replica expiry and the event queue.
The project must keep the module inventory accurate. The set comparison alone cannot prove the contents of a checkpoint.
This scope excludes concurrent writers, storage durability and arbitrary callback state.

## Compositional assurance

`R551` assumes exact integers and one transfer between two stores.
The proof relates the combined discrepancy to the difference between the interface amounts.
The [implementation](../src/orion/Assurance.cpp) bounds each term before arithmetic. The tests check port validity and rejection.

The [review](assurance.py) trusts the producer of each record, its declared dependencies and the independent inventory.
Digests identify content. They cannot establish authenticity or completeness.
The review does not infer numerical accuracy or regional validity from a mathematical proof.

The [history control](history-assurance.json) covers one bounded insertion under the assumptions in the original harness.
The revision identifies the production predicate. The pins identify the inputs to the latest check.
After a harness change, repeat the bounded check and its vacuity probe. Record the previous control and the new results separately.

## Regional contributions

`R552` assumes two distinct endpoints and one directed network edge. The source and selection checks model equality of dataset and origin identifiers.

Python tests cover ordered dates, gaps and full record equality.
The rule model compares two identifiers. The host supplies all implementation inputs at startup.
Tests vary source bytes, roles and version. The proof assumes stable files and distinct identifiers for different implementations.

The proof excludes the reverse direction when both endpoint identifiers agree.
The [runtime checks](../tests/CoreBoundaryTests.cpp) also require canonical identifiers and a network relation.
The [package reader](contribution.py) limits input to 65,536 bytes and rejects duplicate fields.
The graph check requires a closed set of inputs and rejects cycles.

The symbolic release check uses one chain of three nodes.
The [tests](test_contribution.py) cover shared ancestors and separate principal grants.
The [host check](host_admission.py) uses a Linux file watch with a positive control.
It checks the editor and player for two rejected keys in a temporary project.
It assumes a working file watch and trusted host binaries.
These checks cannot establish a contributor's authority, survey accuracy or redistribution rights.

## Directed transfer and measurement review

The obligation for `R546` combines the writer count with one debit and one credit.
The runtime checks require each integrated output in an equation.
An intermediate output can supply another conversion once.
A stock transfer requires a direct read of the debit by the receiving participant.
The trial supports direct pairs only. A private script value without a stock declaration remains outside the account.

The obligation for `R551` combines the stock equation with equality of abstract measurement identifiers.
The reviewer checks the observable, unit, domain, norm, finite tolerance and method.
The trusted inventory must independently supply the fingerprint of the numerical record under `measurement:<evidence>`.

It must also pin the evidence file. Never derive that inventory from the proposed link.
An absent measurement leaves the floating claim unknown.
The proof does not establish the accuracy of the measuring instrument or the truth of the supplied metadata.

## Regional revision guard

The symbolic revision guard uses an unbounded integer and a Boolean validity input.
An invalid report must preserve the revision. The mutation increments it on every report.
Runtime checks cover malformed inputs and retained readings.
The model assumes successful allocation. It does not prove atomicity under concurrent writes.

`R553` models one coordinate of the camera stack. It assumes an exact copy of the saved coordinate.
`R554` models one state field and one grant. Runtime tests also exercise rejected identifiers.
`R555` uses exact integer arithmetic for a half-open interval. The host limits scale and translation.

These checks exclude transport, rasterisation and compiler correctness.
