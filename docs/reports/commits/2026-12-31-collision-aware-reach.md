# Collision detection and collision-aware inverse kinematics in Orion

31 December 2026

## 1. Executive Summary

A hand can reach its target while the forearm crosses another limb.
Orion now checks clearance before it accepts a two-link reach.
The caller selects the joint pairs, obstacles and minimum clearances.
A blocked reach leaves the original pose intact.
A separate triangle query checks the surfaces after deformation.

## 2. Architectural and Behavioural Analysis

The [collision interface](../../../include/orion/Collision.h) belongs to Orion Core.
A project supplies capsule shapes in joint coordinates or fixed obstacles in model coordinates.
The [clearance query](../../../src/orion/Collision.cpp) transforms them into a common frame.
A pair on separate branches of one skeleton lets the caller check self-collision.

The [reach solver](../../../src/orion/CollisionReach.cpp) first tries the preferred bend.
It applies the joint limits and checks the requested position, approach angle and clearance.
It can turn the bend plane about the target axis to find an alternative.

```mermaid
flowchart TD
    A[Copy current pose] --> B[Solve two links]
    B --> C{Target and limits met?}
    C -->|Yes| D{All pairs clear?}
    D -->|Yes| E[Accept candidate]
    D -->|No| F{More bend directions?}
    C -->|No| F
    F -->|Yes| B
    F -->|No| G[Keep original pose]
```

The [surface query](../../../src/orion/SurfaceCrossing.cpp) compares transformed triangle snapshots.
It rejects disjoint bounds before it intersects triangle planes.
A corner on a plane contributes once to the intersection interval.
This prevents a shared vertex from producing a false crossing.

## 3. Mathematical and Scientific Formulation

For pair $i$, let $d_i$ be the minimum distance between the two finite axes.
Let $a_i$ and $b_i$ be the radii and $m_i$ the required margin.
All distances are in metres.
For a non-empty set of pairs the available clearance is

$$
c = \min_i (d_i - a_i - b_i - m_i).
$$

A candidate must satisfy $c \ge 0$.
The distance from the end joint to its target must also be within the specified tolerance.
An axis of zero length represents a sphere.

## 4. Quantitative Findings and Visualisations

The [regression suite](../../../tests/CoreCollisionTests.cpp) adds 12 cases across four requirements.
The core test inventory increases from 517 to 529.

```mermaid
pie showData
    title Collision tests by requirement
    "R562 Capsule contact" : 3
    "R563 Surface crossing" : 3
    "R564 Pose clearance" : 2
    "R565 Constrained reach" : 4
```

The solver samples each side of the preferred bend in steps of 5 degrees.
It uses six refinements after it finds a clear alternative.
A narrow interval can fall between the samples.

## 5. Verification Evidence

All 12 collision cases passed in the development run.
The shared-vertex regression first failed in both query orders.
It now accepts contact and detects the crossing when the second triangle is reflected.

| Requirement | Test suite | Control |
| --- | --- | --- |
| `R562` | `CapsuleContact` | Distinguish contact, separation and penetration, including point axes. |
| `R563` | `SurfaceCrossing` | Detect transverse crossings and permit a shared corner. |
| `R564` | `PoseClearance` | Move a branch and reject an invalid pair. |
| `R565` | `CollisionAwareReach` | Preserve a clear bend and leave a blocked pose unchanged. |

Run the four suites with the following command.

```sh
./build/dev/core_tests --gtest_filter='CapsuleContact.*:SurfaceCrossing.*:PoseClearance.*:CollisionAwareReach.*'
```

## 6. Risks and Limitations

The [proofs](../../../verification/TCB.md) check gap signs, interval separation, the minimum clearance and conditional pose selection.
The caller must select suitable shapes and pairs.
The surface query excludes coplanar contact and complete containment.
A check at one pose cannot establish clearance between simulation ticks.
