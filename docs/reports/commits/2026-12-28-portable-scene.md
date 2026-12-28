# Engineering Report: Portable Scene

- **Date:** `2026-12-28`
- **Scope:** `18` non-report file(s), `+829` / `-7` lines (`Delta = +822` LOC)

## 1. Executive Summary

The workbench needs the same navigation and selection rules on native and browser hosts.
The portable scene preserves the camera and restricts script operations.
Seven manual and scripted transitions agreed. All 508 core tests passed.

## 2. Architectural and Behavioural Analysis

```mermaid
flowchart LR
    Commit["Repository Diff"]
    S0["projects (6 files, +403/-0)"]
    Commit --> S0
    S1["include (1 files, +90/-0)"]
    Commit --> S1
    S2["src (1 files, +85/-0)"]
    Commit --> S2
    S3["model (1 files, +85/-0)"]
    Commit --> S3
    S4["(root) (4 files, +74/-7)"]
    Commit --> S4
    S5["tests (1 files, +54/-0)"]
    Commit --> S5
    Gate["Verification Gates"]
    S0 --> Gate
    S1 --> Gate
    S2 --> Gate
    S3 --> Gate
    S4 --> Gate
    S5 --> Gate
```

```mermaid
sequenceDiagram
    autonumber
    participant Dev as Developer or Agent
    participant Git as Git Hook or CI
    participant Gate as Vanguard Verification
    Dev->>Git: Stage changes and commit message
    Git->>Gate: Classify diff and validate report
    Gate-->>Git: PASS, EXEMPT, or FAIL verdict
    Git-->>Dev: Accept or block commit
```

## 3. Mathematical and Scientific Formulation

The camera projects a scene coordinate with an integer scale and offset.
A denied command must preserve selection, visibility and highlight.

$$
p = z x + t, \qquad 1 \le z \le 16
$$

$$
\Delta L = L_{\text{added}} - L_{\text{deleted}} = 829 - 7 = 822
$$

$$
\mu_L = 46.44\ \text{LOC/file}, \qquad \sigma_L = 44.68\ \text{LOC/file}
$$

## 4. Quantitative Findings and Visualisations

![Subsystem diff profile for portable-scene](figures/2026-12-28-portable-scene-diff-profile.svg)

```mermaid
xychart-beta
    title "Total Line Churn by Subsystem (LOC)"
    x-axis ["projects", "include", "src", "model", "(root)", "tests"]
    y-axis "Changed Lines" 0 --> 410
    bar [403, 90, 85, 85, 81, 54]
```

| Subsystem | Files | Added | Deleted | Total Churn |
| :--- | ---: | ---: | ---: | ---: |
| `projects` | 6 | +403 | -0 | 403 |
| `include` | 1 | +90 | -0 | 90 |
| `src` | 1 | +85 | -0 | 85 |
| `model` | 1 | +85 | -0 | 85 |
| `(root)` | 4 | +74 | -7 | 81 |
| `tests` | 1 | +54 | -0 | 54 |
| `verification` | 4 | +38 | -0 | 38 |

## 5. Verification Evidence

The development verification target passed all twelve gates. All fourteen headless checks passed.
Run `sh projects/workbench/build.sh` to compare native and browser output.
The module has no browser imports. The offline geometry replay matched both reference features.

## 6. Risks, Limitations, and Trade-Offs

Clang and the linker remain bootstrap dependencies. The scene accepts up to 4096 identifiers.
The geometry replay covers edge subdivision only.
