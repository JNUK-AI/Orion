# Admission of trial transfers and numerical evidence

## Executive Summary

The [audit](2026-12-26-architecture-audit.md) found two ways to accept an incomplete account.
Orion now checks transfer coverage before it calls a participant.
It also checks the identity of a numerical measurement before using it to support a claim.
The [regional study](../../../../Resolution/docs/reports/commits/2026-12-26-architecture-remediation.md) applies these controls to a reviewed trial.
Physics remains on hold.

## Architecture and recovery

The [exchange](../../../src/orion/Exchange.cpp) checks `R546` after it assigns each field to one writer.
Each integrated output must occur in an account.
Each key can occur once per direction. An intermediate result can feed another conversion.
A held power sample represents a rate. It cannot replace an integrated amount.

```mermaid
flowchart LR
    Ports[Writer and port checks] --> Cover{Complete accounts?}
    Cover -->|No| Reject[Reject the plan]
    Cover -->|Yes| Stage[Stage private replies]
    Stage --> Check{All balances close?}
    Check -->|No| Retry[Keep opening revision]
    Check -->|Yes| Publish[Commit once]
```

![Trial publication](figures/2026-12-26-architecture-h.svg)

A source debit must supply one destination credit. The destination must read that source field.
The two ports must agree on the kind, sign, unit and time contract.
A missing or repeated leg gives `invalid_argument` before the first step.
A bad receipt during execution leaves the last committed snapshot available for retry.

## Equation and evidence

For one declared pair, require $S_0-S_1=q_s=q_d=D_1-D_0$.
A correct local debit and a correct local credit can still have different amounts.
Keep the interface equality and both local checks.

The [reviewer](../../../verification/assurance.py) checks `R551` against a separate current inventory.
The proof and numerical record must agree on the guarantee and measurement.
The measurement includes an observable, unit, domain, norm, non-negative finite tolerance and method.
Retain the existing revision, implementation, scope, bounds and dependency checks.

An independent evidence producer must index the complete measured record under `measurement:<evidence>` and pin its source file.
The reviewer does not create this entry from the submitted premise.
An absent or incompatible result leaves the floating claim unknown.
Expired inputs still produce a stale verdict. See the [trust boundary](../../../verification/TCB.md#directed-transfer-and-measurement-review).

## Verification results

The initial `ExchangeAdmission.Legs` test admitted absent, repeated and reversed legs.
The initial temperature example gave `proved` for an energy claim.
The corrected [exchange cases](../../../tests/CoreExchangeTests.cpp) passed all eight admission and commit tests.
The five [assurance cases](../../../verification/test_assurance.py) passed with a matching control and deliberate substitutions.

Run `build/dev/core_tests --gtest_filter='Exchange*'` and `python3 -B verification/test_assurance.py`.
The additional case increases the core minimum and exact performance count from 501 to 502.
The time and memory limits remain unchanged.

These controls apply to declared trial accounts and trusted evidence inventories.
They supply no proof of physical accuracy or completeness of an undeclared private model.
