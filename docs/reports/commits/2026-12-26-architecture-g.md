# Phase G · Session fields and evidence references

## Executive Summary

Jonathan Noble approved decision 005 and the environmental field scope of decision 003 for Phase G on 26 December 2026.
Play now retains a versioned environment across registry changes.
Source and derivation references support regional inspection. The motion profile and physics programme remain unchanged.

## Architecture and scope

[Roadmap](../architecture/2026-12-26-world-roadmap.md) · [Regional manifest](../../../../Resolution/docs/reports/commits/2026-12-26-architecture-g.md)

`R544` adds [field sampling](../../../include/orion/FieldProvider.h) to the existing profile contract in `R324`.
The [registry](../../../include/orion/Simulation.h) copies a validated configuration for future sessions.
Each Play instance retains a shared immutable provider until stop. Pause keeps the same binding.
A later call to `selectEnvironment` selects local settings for the next session.

```mermaid
flowchart LR
    Registry[Registry] --> Play[Bind at Play]
    Play --> Check{Valid frame and snapshot?}
    Check -->|No| Missing[Unavailable]
    Check -->|Yes| Cell{Covered?}
    Cell -->|Yes| Reading[Return evidence]
    Cell -->|No| Policy[Apply explicit coverage policy]
```

![Field sample](figures/2026-12-26-architecture-g.svg)

## Sampling equation

For $t=n/d$ and integer second limits $a,b$, require $a \le \lfloor n/d \rfloor < b$.
Apply the same half-open convention to each spatial axis in metres.
The [implementation](../../../src/orion/FieldProvider.cpp) rejects overlapping cells in one state.
An assumed reading applies only to its request. An invalid request cannot use a fallback.

A local scene uses the `constant/1` snapshot in `local/unlocated`.
The result retains the full selected profile. A spatial provider supplies absolute pressure independently of motion.
The regional adapter owns unit conversion, uncertainty and the decision to use constant cells.

`R545` uses [evidence references](../../../include/orion/Evidence.h) with existing generation keys.
A scenario identifies a prediction. A recipe identifies the generator, parameters, stream and ordered inputs.

## Verification results

The original profile returned one pressure for both cells.
[Tests](../../../tests/CoreFieldTests.cpp) check adjacent cells, missing inputs, replacement, restart and an explicit assumption.
They reject incomplete references and empty derivations.
See the [proof boundary](../../../verification/TCB.md#fields-and-evidence).
