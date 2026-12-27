# Phase P · Measure local capacity and bound vertex streams

## Executive Summary

Orion checks six limits for each measured load.
A failed load blocks support for every larger load.
The visible editor trial exposed a signed offset failure in the software renderer.
The renderer now uses separate vertex streams when one buffer would exceed the signed byte range.
The [Resolution trial](../../../../Resolution/docs/reports/commits/2026-12-27-architecture-p.md) covers up to six local districts.

## Architecture and model

The [model](../../../model/Orion.sysml) assigns the [capacity checks](../../../verification/capacity.py) to `R550` and the [vertex layout](../../../src/orion/graphics/VertexLayout.h) to `R08`.
For vertex count $n$, stride $s$ and byte bound $B=2^{31}-1$, the admission condition is $n \leq \lfloor B/s \rfloor$.
The test checks both sides of the limit without a large allocation.
The same layout applies to shadow, material and transparent passes.

```mermaid
flowchart LR
    Count --> Packed{Packed stream fits}
    Packed -->|Yes and binding available| Interleaved
    Packed -->|No| Attributes{Separate streams fit}
    Attributes -->|Yes| Separate
    Attributes -->|No| Reject
```

## Verification results

The first evaluator accepted a larger load after failure and missed a truncated trace.
The [capacity tests](../../../verification/test_capacity.py) now check invalid evidence, limit equality, throughput and the first mismatch.

The [escape record](../../../verification/escapes/ESC-2026-001.json) describes two visible software editor crashes.
Mesa sign-extended a vertex offset in the shadow pass. A hidden editor did not submit this view.
The original layout failed `Raster.VertexStreamRange`. After repair all 34 raster tests passed.

The separate clang-tidy run initially reported 511 errors in the renderer and raster tests.
The final run passed with the new headers in scope. The test helpers retain GoogleTest comparisons and report the call location.

Run `clang-tidy -p build/dev src/orion/graphics/Renderer.cpp tests/GraphicsTests.cpp` and `ctest --preset headless -R '^(Raster[.]|Design[.]Capacity$)'`.
Run `SDL_VIDEODRIVER=x11 python3 -B verification/graphics_inventory.py EDITOR WORLD 'Radeon RX 9060 XT'` on the native desktop.
The [probe](../../../verification/graphics_inventory.py) compares hidden and visible inventory on llvmpipe and Radeon hardware.
All four modes agreed on one stock camera, 25 Courageous entities and 11 Chepstow entities.
The checks cover authoring properties. They do not compare pixels.

## Reproduction

The starting revisions were Orion `751e7339a2f359c8a39e591b44b01aabc280447b` and Resolution `8a7b26a2466c28a26c562d72543f4f0cf5b52806`.
Both use Vanguard `e265fb2cd6ad5988b3ef773fd94f8b63da7c6dc3`.
The measurements include the local Phase P changes.
The trial uses synthetic district inputs. It gives no evidence for regional predictions, distributed scheduling or planetary storage.
Physics remains on hold.

![Highest budget use](figures/2026-12-27-architecture-p.svg)
