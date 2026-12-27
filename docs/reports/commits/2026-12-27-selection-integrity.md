# Preserve source and selection identity

## Executive Summary

Two Resolution trials exposed missing controls in the regional workflow.
A private source check ignored a dataset change. A partial edit split a retained manual setting and blocked the next run.
Orion now checks the complete source key and joins adjacent intervals with the same full selection.
Resolution supplies the dataset policy and keeps each review decision.
All seven local contribution tests passed after the change.

## Architecture and allocation

The [model](../../../model/Orion.sysml) assigns regional checks to `R552`.
The [contribution module](../../../verification/contribution.py) accepts ordered source dates and data records from the caller.
It requires equal provider, dataset and feature keys with $start ≤ time < end$ for a bounded interval.
An empty end leaves the interval open.

```mermaid
flowchart LR
    Evidence --> Key --> Validity --> Selection
    Selection --> Review --> Intervals
    Intervals --> Equality --> Product
    Review --> Receipt
```

## Analysis and verification results

The [tests](../../../verification/test_contribution.py) failed first because both operations were absent.
Run `python3 -B verification/test_contribution.py`.
The interval test exercises five valid inputs. It also checks that an overlap fails and that input rows remain intact.

```mermaid
pie title Valid interval inputs
    "Equal neighbours joined" : 1
    "Changed value or metadata retained" : 3
    "Gap retained" : 1
```

The [proof](../../../verification/smt/R552.py) retains the endpoint and ancestor checks.
Dataset and origin equality are necessary conditions. The [boundary](../../../verification/TCB.md) describes the limits.
Resolution checks the full receipt and the resulting simulation in a separate store.
