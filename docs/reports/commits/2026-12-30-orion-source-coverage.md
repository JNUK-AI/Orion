# Orion source coverage with Vanguard dbea860

30 December 2026

## 1. Executive Summary

The build and the style checks used different file lists.
The style checks selected Vanguard files and missed some Orion files.
Orion now checks the two lists against the build manifest.
The combined build passed all 734 headless tests with the new Vanguard revision.

## 2. Architectural and Behavioural Analysis

The [project profile](../../../vanguard.toml) selects the Orion launchers by file name in the shared tools directory.
It includes tests, projects and proof code.
The [source checker](../../../cmake/CheckSource.py) reports each missing or extra file.
A change to the profile starts the check again.

```mermaid
flowchart LR
    C[CMake source manifest] --> D{Same paths?}
    F[Vanguard format targets] --> D
    S[Vanguard comment targets] --> D
    D -->|No| E[Report the path and list]
    D -->|Yes| P[Check source contracts]
```

The Doxygen profile now names the source directory that contains 74 implementation files.
Both Doxygen inputs include the three bounded proof harnesses.

## 3. Mathematical and Scientific Formulation

Let $B$ contain the paths from the build manifest.
Let $F$ and $S$ contain the paths for the format and comment checks.
Requirement `R19` rejects a difference in either direction.

$$
|B \mathbin{\triangle} F| + |B \mathbin{\triangle} S| = 0
$$

## 4. Quantitative Findings and Visualisations

The change adds 194 lines and removes 94 lines in 49 files outside this report.
Most changes in the tests correct the documentation.

![Lines added and removed by directory](figures/2026-12-30-orion-source-coverage-diff-profile.svg)

## 5. Verification Evidence

The verification run included the Putting Challenge project.
The standards check covered 414 Python files and 281 C++ files with zero findings.

| Check | Result |
| --- | --- |
| `SourceChecks.ChecksProjectInventory` | Failed before the fix. Passed with the missing proof, extra dependency and valid controls. |
| `cmake --build --preset dev --target check-source check-format api` | Passed |
| `cmake --build --preset dev --target verify_all` | Passed all 12 gates and 363 model obligations |
| `ctest --preset headless` in three groups | 710 runtime, 10 quality and 14 formal tests passed without skips |
| `Design.Assurance` | Rejected the stale record and accepted the replay |

The proof declarations changed the history harness digest.
The preprocessor produced identical inputs for all three harnesses with `__ESBMC__` defined.
The bounded check for `R02` passed and the false assertion failed as expected.
The [record](../../../verification/history-assurance.json) retains the previous reference.
A change to each of the five inputs independently gave a stale result under `R551`.

## 6. Risks and Limitations

Path equality cannot detect a directory missing from all three lists.
An independent comparison with Git and the Doxygen XML found all 281 paths.
Check new source roots against the repository inventory.
Keep the profile, the submodule revision and the proof records together during a rollback.
