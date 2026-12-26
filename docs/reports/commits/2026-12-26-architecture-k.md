# Phase K · Validation for local contributions

## Executive Summary

Jonathan Noble approved decision 011 for Phase K on 26 December 2026.
Orion checks package limits, dependency closure and network direction.
Resolution retains responsibility for source terms, contributor permissions and publication.

## Architecture

[Roadmap](../architecture/2026-12-26-world-roadmap.md) · [Regional review](../../../../Resolution/docs/reports/commits/2026-12-26-architecture-k.md)

The [reader](../../../verification/contribution.py) accepts one bounded data object.
It rejects duplicate keys, excessive nesting and unsupported numbers. It never executes a supplied generator.
Every dependency must exist. A cycle prevents admission.

```mermaid
flowchart LR
    Input[Bounded input] --> Schema[Project contract]
    Schema --> Graph[Dependency closure]
    Graph --> Boundary[Check adjacent links]
    Boundary --> Review[Regional review]
```

![Validation](figures/2026-12-26-architecture-k.svg)

## Equation and scope

For each node $v$, the closure is $C(v)=\{v\}\cup\bigcup_{u\in D(v)} C(u)$.
The reader accepts up to 65,536 bytes and the graph accepts up to 256 nodes.
For `R552` the [network comparison](../../../include/orion/Boundary.h) requires two distinct persistent keys in the same direction.
A matching local handle cannot establish agreement.

## Verification results

Run `ctest --preset headless -R '^(Design[.]Contribution|BoundaryAgreement[.])'`.
The tests reject reversed edges, invalid endpoints, duplicate inputs and missing predecessors.
A valid graph with a shared ancestor resolves each input once.
See the [verification boundary](../../../verification/TCB.md).
