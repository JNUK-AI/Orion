# Engineering Report: Vanguard Incident Escalation

- **Date:** `2026-12-27`
- **Scope:** `4` non-report file(s), `+30` / `-3` lines (`Delta = +27` LOC)

## 1. Executive Summary

This change updates the `tools/vanguard` submodule from `e265fb2` to `4aaa70e` (`5` upstream commits) and aligns Orion with the updated governance policy and strict verification gates.
It installs the managed incident-escalation block in `AGENTS.md` and adds `engineering-incident-response` to the `16` pinned workflow skills.
It enables six strict opt-in checks in `vanguard.toml` and raises the sanitiser build timeout from `180.0 s` to `300.0 s`.
It registers `incident_policy_check`, `escape_registry_check`, and `assurance_debt_check` in `CMakeLists.txt`.
All `18/18` fast checks, `4/4` standards/Doxygen/coverage/sanitiser checks, and `verify_all` (`360/360` requirements, `12` test-matrix gates, `0` code-standards findings) passed.

## 2. Architectural and Behavioural Analysis

The update keeps project rules, model verification, and incident governance aligned without changing runtime engine code.

```mermaid
flowchart LR
    Sub["tools/vanguard (4aaa70e)"] --> Policy["AGENTS.md incident policy"]
    Sub --> Gates["vanguard.toml strict flags"]
    Policy --> CTest["CMakeLists.txt governance tests"]
    Gates --> CTest
    CTest --> Verify["verify_all (360 requirements)"]
```

```mermaid
sequenceDiagram
    autonumber
    participant Dev as Developer or Agent
    participant Git as Git Hook or CI
    participant Gate as Vanguard Verification
    Dev->>Git: Stage changes and commit message
    Git->>Gate: Check policy, gates, and report
    Gate-->>Git: PASS, EXEMPT, or FAIL verdict
    Git-->>Dev: Accept or block commit
```

## 3. Mathematical and Scientific Formulation

The change updates `4` files across `2` subsystems with zero net runtime code change.
Requirement traceability coverage remains complete:

$$
C_{\text{req}} = \frac{360}{360} = 100\%
$$

The sanitiser build timeout margin against the measured standalone `host_sanitisers_and_fuzz_check` duration (`139.01 s`) and the `verify_all` `fuzz_sanitisers` duration (`134.657 s`) is:

$$
T_{\text{san}} = 300.0\ \text{s}, \qquad \Delta T_{\text{standalone}} = 300.0\ \text{s} - 139.01\ \text{s} = 160.99\ \text{s}
$$

$$
\Delta L = L_{\text{added}} - L_{\text{deleted}} = 30 - 3 = 27
$$

$$
\mu_L = 8.25\ \text{LOC/file}, \qquad \sigma_L = 5.93\ \text{LOC/file}
$$

## 4. Quantitative Findings and Visualisations

![Subsystem diff profile for vanguard-incident-escalation](figures/2026-12-27-vanguard-incident-escalation-diff-profile.svg)

```mermaid
xychart-beta
    title "Total Line Churn by Subsystem (LOC)"
    x-axis ["(root)", "tools"]
    y-axis "Changed Lines" 0 --> 40
    bar [31, 2]
```

| Subsystem | Files | Added | Deleted | Total Churn |
| :--- | ---: | ---: | ---: | ---: |
| `(root)` | 3 | +29 | -2 | 31 |
| `tools` | 1 | +1 | -1 | 2 |

## 5. Verification Evidence

The following checks ran after applying the changes:

- **Policy check (sandboxed):** `python3 tools/vanguard/vanguard.py incident-policy . --check --vanguard-rel tools/vanguard` exited `0` with `status=current` and `skill_available=True`.
- **Source and format checks (sandboxed):** `cmake --build --preset dev --target check-source check-format` exited `0` (`263` formatted files).
- **Fast CTest gates (sandboxed):** `ctest --preset headless --output-on-failure -R '^(Design[.]|webkit_format_check$|module_dag_check$|ste100_style_check$|commit_report_check$|incident_policy_check$|escape_registry_check$|assurance_debt_check$)'` passed `18/18` in `7.30 s`.
- **Deep CTest gates (sandboxed, sequential):** `code_standards_check` (`92.61 s`), `doxygen_coverage_check` (`32.93 s`), `host_coverage_check` (`47.05 s`), and `host_sanitisers_and_fuzz_check` (`139.01 s`) passed `4/4` in `311.61 s`.
- **Full verification (`verify_all`, unsandboxed for external `esbmc` and `syster` symlinks):** `cmake --build --preset dev --target verify_all` exited `0` with `sysml_verify passed`.
  It verified `4` pinned tools, `2` `SysML` files, `11` ABI enums, `360` traced requirements (`100%`), and `192` files with zero orphans.
  It passed `360` SMT scripts, `3` BMC harnesses with vacuity probes, and `3` TLA+ specs.
  It passed `12/12` test-matrix gates (`fuzz_sanitisers`: `134.657 s`, `454050 kB` RSS; `performance_core`: `505` checks, `2.447 s`, `65717 kB` RSS).
  It passed `code-standards` (`python=411`, `cpp=266`, `cpp23_exemptions=0`, `findings=0`).

## 6. Risks, Limitations, and Trade-Offs

- **Deferred strict option:** `proofs.require_owned_proof_waivers` remains disabled because `tools/vanguard/vanguard/assurance_debt.py` currently classifies all `52` `max_clean_allow_per_rule = 0` caps as unowned `suppression_cap` debt items.
- **Timeout baseline:** Before raising `timeout_s` from `180.0 s` to `300.0 s`, `sanitiser_core_tests` timed out at `180.0 s` under both parallel contention and standalone execution. The increased timeout changes no sanitiser flag or assertion requirement.
- **Host boundary:** `verify_all` ran outside the sandbox only so `.cache/verify-tools/bin/esbmc` and `syster` symlinks resolved. All other checks ran inside the sandbox.
- **Rollback:** Revert the commit to restore the previous `tools/vanguard` pin (`e265fb2`), `AGENTS.md`, `vanguard.toml`, and `CMakeLists.txt`.
