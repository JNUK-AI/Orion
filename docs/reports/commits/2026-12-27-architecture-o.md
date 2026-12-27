# Phase O · Control local contribution review

## Executive Summary

Orion now checks required capabilities before it returns a package to a host.
The contributor and reviewer must have separate identities and the correct grants.
The source check includes indirect inputs across the dependency graph.
A process test observes both hosts during rejection of a project.
The [regional trial](../../../../Resolution/docs/reports/commits/2026-12-27-architecture-o.md) uses only synthetic submissions.
Physics remains on hold.

## Architecture and ownership

The [model](../../../model/Orion.sysml) assigns host admission to `R532` and contribution checks to `R552`.
The host supplies installed keys, authenticated names and permissions.
The [reader](../../../verification/contribution.py) accepts data only.
A package cannot install a module or grant permission.

```mermaid
flowchart LR
    Input --> Capabilities --> Review
    Grants --> Review
    Review --> Sources --> Decision
    Dependencies --> Sources
```

![Local boundary](figures/2026-12-26-architecture-i.svg)

## Equation and scope

For product $p$ with dependency set $D(p)$, the required inputs are $S(p)=I(p)\cup\bigcup_{q\in D(p)} S(q)$.
Here $I(p)$ contains direct inputs.
The [proof](../../../verification/smt/R552.py) checks one chain of three nodes.
The graph tests also cover shared inputs and missing predecessors.

## Verification results

The original reader accepted a request for an unknown module.
All five [reader tests](../../../verification/test_contribution.py) passed after the change.
The [Linux probe](../../../verification/host_admission.py) opened the library copy as a positive control.
The editor and player rejected the two unknown keys and left the project unchanged.
The watch recorded no library open from either host.
This test covers the specified launch paths only.
