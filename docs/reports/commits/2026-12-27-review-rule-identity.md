# Identify the implementation behind a review

## Executive Summary

Resolution used the same rule name for two different selection algorithms.
Orion now identifies each rule by its version and the contents of its named source files.
A pending comparison must match the active identity before publication.
A directory move or change of input order preserves the identity.
Resolution owns the district policy, earlier records and reviewer decisions.

## Architecture and allocation

The [model](../../../model/Orion.sysml) assigns the shared comparison to `R552`.
The [contribution module](../../../verification/contribution.py) sorts the logical roles and includes the version in the digest.
Supply trusted files when the host starts. Keep the installation stable during execution.
Missing files prevent initialisation. A digest identifies inputs and confers no authority.

```mermaid
flowchart LR
    Version --> Identity
    Sources --> Identity
    Identity --> Compare
    Ticket --> Compare
    Compare --> Match
    Compare --> Refusal
```

## Analysis and verification results

The first test run lacked the identity operation.
Run `python3 -B verification/test_contribution.py` from the Orion root.
The [test](../../../verification/test_contribution.py) changes one input at a time and checks the stale comparison diagnostic.
A valid approval requires $recorded = active$.

```mermaid
pie title Identity comparisons against the original
    "Same after reordering or relocation" : 2
    "Different version or exchanged roles" : 2
    "Different bytes in one input" : 2
```

The [proof](../../../verification/smt/R552.py) retains the earlier obligations.
It models identifier equality and a mutant that omits the comparison.
The [verification boundary](../../../verification/TCB.md) describes input completeness and the assumed identity relation.
