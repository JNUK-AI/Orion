# Organise Orion sources and resolve compiler diagnostics

## Executive Summary

The original `clang-tidy` command reported 503 errors in Orion.
The same profile now reports zero errors across the 8 translation units in that run.
The [source layout](../../../ARCHITECTURE.md#source-layout) describes the new locations.
The physics programme remains on hold.

## Architecture and behaviour

Seven wastewater implementations and their tests share one module.
The public headers and entry points retain their names.
The collector updates a pending balance with the original collection key.
The foul route check appends each reach before it checks the next endpoint.
The generation code retains its ordering for reversible routes.

```mermaid
flowchart LR
    Model[Requirement] --> Source[Implementation]
    Model --> Test[Compiled test]
    Source --> Check[Static analysis]
    Source --> Test
    Test --> Review[Verification review]
    Check --> Review
```

![Regional ownership](figures/2026-12-26-architecture-i.svg)

## Formal analysis and verification

For `R521`, the minimum count $m$ takes values 4, 8 and 16.
For $n>0$, the reference checks $\lceil m/n \rceil=1$ against $n \ge m$.
The harness tests zero separately and now admits every unsigned count.
It retains the negative probe and the production predicate.
The model does not prove floating point accuracy.
The 502 core tests passed, including sewer rejection and recovery controls.

## Quantitative results

| Measure | Before | After |
| --- | ---: | ---: |
| Translation units in the diagnostic run | 8 | 8 |
| Diagnostics treated as errors | 503 | 0 |

Run `cmake --preset dev` and then `clang-tidy -p build/dev src/orion/{Residency,Generation}.cpp src/orion/wastewater/{Foul,Collection}.cpp tests/{CorePhysics002Tests,CoreResidencyTests}.cpp tests/orion/wastewater/SewerTests.cpp verification/bmc/Subdivision.cpp` in Bash.
These counts describe the original diagnostic inventory.
The full Vanguard checks cover the project separately.
