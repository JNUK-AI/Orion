# World physics phase 002

## Executive Summary

Orion now compares numerical trials with independent analytical solutions.
Each benchmark defines a domain, method, accuracy budget and refinement sequence.
A solver receives only a partition count. An unstable trial cannot run.
A candidate with a non-finite component cannot replace the previous state.

## Verification flow

The [phase contract](../../plans/2026-12-26-world-physics/phases/phase-002.MD) covers `R511` to `R521`.
The active suite check follows each physical trace to the compiled test and its proof file.
The [catalogue](../../../README.md#independent-solver-checks) fixes the four cases before a trial starts.

```mermaid
flowchart LR
    Model[Physical requirement] --> Suite[Compiled objective]
    Model --> Proof[Proof file]
    Suite --> Limits{Declared and stable?}
    Limits -->|No| Reject[Reject trial]
    Limits -->|Yes| Trial[Compute length]
    Trial --> Error[Measure absolute error]
    Reference[Independent reference] --> Error
    Error --> Check{Convergent and accurate?}
    Check -->|No| Reject
    Check -->|Yes| Accept[Accept benchmark]
```

## Error and convergence equations

For a trial value and a reference in metres, use the absolute scalar norm.
The first term in the bound has units of length. The second coefficient is dimensionless.

$$
e = |x_{trial}-x_{ref}|, \qquad e \leq a+r|x_{ref}|
$$

At a reference of 2 m, the inclusive upper reading is 2.0625 m.
The next larger representable value fails. At zero the absolute floor alone applies.

For the linear velocity case, the integral over one second gives a displacement of 1 m.
Each left endpoint underestimates the mean velocity of its interval by one step in normalised coordinates.
For the spatial case, the mean of the quadratic field on the unit interval is one third.
With equal cells, the midpoint error is the square of the spacing divided by twelve.

$$
e_{time}(n)=\frac{1}{n}\,\mathrm{m},\qquad
e_{space}(n)=\frac{1}{12n^2}\,\mathrm{m}
$$

![Analytical errors at four, eight and sixteen subdivisions](figures/2026-12-26-world-physics-002.svg)

## Test results and limits

The eleven suites passed in development and Release builds. Each suite detected a fault in an isolated copy.
In particular, subtracting the trial from itself admitted 3 m against a 2 m control and failed the test.
The checks also rejected an absent proof, repeated grid, incompatible unit and missing credit.
A callback that throws on entry confirmed rejection before execution for an unstable partition.

A single Release process repeated the ten existing physical controls 100 times before and after the change.
The same 1,000 invocations passed each time. Elapsed time changed from 0.34 s to 0.52 s.
Peak memory changed from about 11.1 megabytes to 11.7 megabytes.

Concurrent builds limit the comparison. The core performance budget is 15 s and approximately 524 megabytes.
This phase adds no simulation worker or new deadline.

The editor and player opened a temporary world with Mesa software rendering.
There are no new keyboard controls or colour indicators. Hardware graphics were not tested.
The [proof boundary](../../../verification/TCB.md#physical-evidence-and-solver-limits) lists the assumptions.
The synthetic cases do not predict Chepstow behaviour or establish stability for another equation.
