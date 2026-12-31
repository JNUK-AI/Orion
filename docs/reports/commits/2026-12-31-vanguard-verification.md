# Incremental verification for Orion

31 December 2026

## 1. Executive Summary

Orion now uses Vanguard `929e0ef`. Each push checks the coding standards once.
The verification build can reuse individual objects and successful proofs.
The twelve test gates took 54.02 s with a warm compiler cache.
The previous run took 137.96 s.
Both runs checked the same number of cases in each gate.

## 2. Architectural and Behavioural Analysis

The [push launcher](../../../.githooks/pre-push) checks the [policy](../../../vanguard.toml)
before it calls Vanguard. It rejects a configuration that omits the standards check from formal verification.
The pre-commit and standalone checks remain independent.

```mermaid
flowchart TD
    A[Check push policy] --> B[Check toolchain and proof inputs]
    B --> C{Valid matrix for this revision?}
    C -->|Yes| D[Read verified matrix]
    C -->|No| E[Run all twelve gates]
    D --> F[Check test coverage of requirements]
    E --> F
    F --> G[Scan all first-party sources once]
    G --> H[Check commit report and governance]
```

The [compiler launcher](../../../tools/verification/compiler) uses the system compiler.
When available, ccache checks the compiler contents and the preprocessed input.
The launcher always invokes the compiler directly for links and multi-source fuzz builds.

## 3. Mathematical and Scientific Formulation

Let $t_i$ be the elapsed time of gate $i$ in seconds.
The total $T = \sum_{i=1}^{12} t_i$ excludes the time to start the matrix and write its reports.
The relative reduction $r$ compares the earlier and later runs.

$$
r = 1 - \frac{54.019}{137.963} \approx 0.608.
$$

## 4. Quantitative Findings and Visualisations

The isolated standards comparison used the same 433 Python and 312 C++ files.
Increasing the worker count from four to eight reduced the scan from 97.60 s to 61.95 s.

| Matrix gate | Earlier run | Warm compiler cache |
| --- | ---: | ---: |
| Coverage | 24.79 s | 4.95 s |
| Sanitisers and fuzz tests | 67.83 s | 7.62 s |
| Other ten gates | 45.35 s | 41.45 s |

The compiler cache supplied all 87 eligible objects on the second build.

```mermaid
pie showData
    title Matrix time with a warm compiler cache in seconds
    "Coverage" : 4.947
    "Sanitisers and fuzz tests" : 7.618
    "Other ten gates" : 41.454
```

## 5. Verification Evidence

The development workspace passed all 826 registered CTest cases with Mesa software rendering.
The full verification target checked 381 requirements. The uncached run passed all 14 design and formal checks.
Both runs gave identical coverage counts and results for all 387 proofs.
The installed push hook reused the verified matrix and 387 proof results in a separate run.
It scanned 434 Python and 312 C++ files with zero findings.

The [verification tests](../../../tests/test_verification_policy.py) for `R19` exercise duplicate dispatch,
a changed archive and a changed secondary source.
The [launcher tests](../../../tests/PrePush.sh) check worker defaults, explicit limits and failure propagation.

## 6. Risks and Limitations

With the two optional Vanguard build caches enabled in isolated tests, both changed inputs
gave the old value of 11 instead of 22. The archive path stayed the same.
Clang recorded only the final source in the dependency file for the multi-source build.
Both Vanguard build caches remain off.
The [verification boundary](../../../verification/TCB.md) describes the trusted inputs.
Use the [fresh verification procedure](../../../CONTRIBUTING.md#incremental-verification) after a change to external dependencies.

These measurements come from individual runs on a workstation with 16 hardware threads.
Other tests ran concurrently. A new commit changes the matrix identity.
