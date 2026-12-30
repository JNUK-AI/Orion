# Cel shading, geometry-aware outlines and skeletal animation in Orion

30 December 2026

## 1. Executive Summary

The golfer's arms changed length during the greeting and the shoes moved with the torso.
The [Putting Challenge](../../../projects/PuttingChallenge/README.md) now uses a 29-joint skeleton and weighted clothing.
Orion draws the same three shading bands and outlines in the player and film exporter.
All 745 headless tests passed.

## 2. Architectural and Behavioural Analysis

The [renderer](../../../src/orion/graphics/Renderer.cpp) uses the surface normal and sunlight direction to select a shading band under `R556`.
The outline pass uses depth and normal changes to mark silhouettes and folds under `R557`.
A change in paint alone does not create an outline.
Both surface controls default to zero.

The [skeleton](../../../include/orion/Skeleton.h) composes joint rotations in parent order under `R558`.
Local hinge and angle limits constrain the pose under `R559`.
The solver aims two links at a target under `R560`.
The CPU blends the joint transforms for the clothing under `R561`.

```mermaid
flowchart LR
    A[Club grip and stance] --> B[Two-link solver]
    B --> C[Joint limits]
    D[Authored rotations] --> C
    C --> E[Forward pose]
    E --> F[Rigid attachments]
    E --> G[Weighted clothing]
    F --> H[Scene]
    G --> H
    H --> I[Cel shading]
    H --> J[Depth and normals]
    I --> K[Outline pass]
    J --> K
    K --> L[Player and film]
```

## 3. Mathematical and Scientific Formulation

Each vertex has up to four non-negative weights.
The sum of the weights must be positive.
For bind transform $B_i$ and current transform $T_i$, the new position is

$$
p' = \sum_i \frac{w_i}{\sum_j w_j} T_i B_i^{-1}p .
$$

The solver preserves both link lengths.
For lengths $a$ and $b$, the target distance $d$ must satisfy the following condition before the solver applies angle limits.

$$
|a-b| \le d \le a+b .
$$

The solver returns the distance from the final joint to the target in metres.

## 4. Quantitative Findings and Visualisations

The first upper arm measured 0.266 m in the previous opening pose.
The [playback tests](../../../projects/PuttingChallenge/PlaybackTests.cpp) now check each 0.312 m arm link on all 1,641 visible ticks.
They also check the shoe positions for the first 361 ticks.
The largest measured error at a gripping wrist was less than 0.001 mm.

![Lines added and removed by directory](figures/2026-12-30-animated-golfer-diff-profile.svg)

## 5. Verification Evidence

| Check | Result |
| --- | --- |
| `ctest --preset headless` in batches | All 745 registered tests passed |
| `cmake --build --preset dev --target verify_all` | All 369 requirements passed the trace and proof checks |
| `ctest --test-dir build/putting` with the animation, rendering and standalone filters | All 22 selected tests passed |
| OpenGL 3.3 compatibility checks | All three selected rendering tests passed |
| `build/putting/player --smoke projects/PuttingChallenge/PuttingChallenge.world` | Passed with Mesa software rendering |
| Vanguard standards scan | No findings in 285 C++ files and 420 Python files |

The [defect record](../../../verification/escapes/ESC-2026-002.json) identifies the missing checks under `R10`.
The previous test verified playback without measuring limb lengths or foot contact.
The [core tests](../../../tests/CoreSkeletonTests.cpp) also cover invalid inputs, unreachable targets and folded hinges.

## 6. Risks and Limitations

The [proofs](../../../verification/TCB.md) cover selected mathematical properties.
The tests exercise the actual floating-point calculations and the runtime meshes.
The checks leave physical GPU performance unmeasured.
The project supplies the pose, weights and surface settings at runtime.
The world file format stays unchanged.
