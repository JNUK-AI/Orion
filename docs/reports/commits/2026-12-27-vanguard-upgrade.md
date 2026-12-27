# Enforce the updated Vanguard rules in Orion

## Executive Summary

Orion and [Resolution](../../../../Resolution/docs/reports/commits/2026-12-27-vanguard-upgrade.md) advance Vanguard from `ef3c1d3` to `e265fb2`.
Both projects expose the 15 upstream skills through `.agents/skills`.
The five additional rules found ten defects in Orion.
The focused scan found none after correction.
The physics programme remains on hold.

## Architecture and controls

Both projects require the standards scan during formal verification.
The profiles set zero allowances and require overflow checks and full mutator coverage without waivers.
The resilience gate checks the measured test count.
Sanitiser runs require active assertions.

```mermaid
flowchart LR
    Report[Receiver report] --> Check{Valid status and revision}
    Check -->|Yes| Publish[Advance index once]
    Check -->|No| Keep[Preserve index]
    Publish --> Lookup[Check subsequent lookup]
    Keep --> Lookup
```

![Regional ownership](figures/2026-12-26-architecture-i.svg)

For revision $r$, acceptance gives $r'=r+1$ and rejection gives $r'=r$.
`R548` tests rejection, revision exhaustion and retention of unrelated records.
Subdivision uses quotient and remainder to avoid overflow during rounding.

## Formal analysis and verification evidence

The focused tests and revision obligations passed.
An acceptance witness guards against vacuity.
A faulty transition must violate the obligation.
The symbolic model covers the revision guard.
It cannot prove library allocation behaviour or the complete implementation.
The rejection tests inspect subsequent state to expose masked failures.

## Quantitative results and limitations

`operational_results` covers Orion and Resolution.
The portfolio check recorded `worktree_unchanged=true`, `unavailable_count=0`, `synthetic_results=[]` and `overlay_is_consumer_release=false`.
The default runner checked availability only.
Separate standards scans found zero new, unchanged or resolved findings under the previous profiles.
The additional rules exposed the findings above.

The separate `clang-tidy` comparison decreased from 527 to 503 diagnostics in the affected files.
No new diagnostic message remained.
The historical diagnostics still fail that separate check.
No compiler, solver or container change was necessary.
This comparison grants no release approval.
