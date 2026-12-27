"""Review portable assurance records against a separate current inventory."""

import hashlib
import json
import math
import re
from pathlib import Path

import records

ROOT = Path(__file__).resolve().parents[1]
KINDS = {"structural", "mathematical", "implementation", "numerical", "empirical"}
SUCCESS = {"proved", "bounded", "tested"}


def fingerprint(value):
    """Identify a complete upstream record including its premises."""
    return hashlib.sha256(json.dumps(value, sort_keys=True).encode()).hexdigest()


def inventory(root, requirement, paths):
    """Scope model changes to the named contract and its verification trace."""
    model = (root / "model" / (root.name + ".sysml")).read_text()
    marker = f"    requirement <{requirement}>"
    records.require(model.count(marker) == 1, requirement)
    contract = model.split(marker)[1].split("\n    }", 1)[0]
    trace = f'requirementId = "{requirement}";'
    records.require(model.count(trace) == 1, requirement)
    objective = model.split(trace)[0].rsplit("    verification def ", 1)[-1]
    block = contract + objective + model.split(trace)[1].split("\n    }", 1)[0]
    versions = {f"{root.name}/{requirement}": fingerprint(block)}
    for name in paths:
        path = (root / name).resolve()
        records.require(path.is_relative_to(root), name)
        if path.is_file():
            versions[f"{root.name}/{name}"] = hashlib.sha256(
                path.read_bytes()
            ).hexdigest()
    return versions


def history():
    """Keep the original bounded result and its versioned assumptions."""
    return records.read(ROOT / "verification/history-assurance.json")


def current_history():
    """Collect only inputs relevant to eviction."""
    return inventory(
        ROOT,
        "R02",
        [
            "src/orion/History.h",
            "verification/toolchain.lock",
            "verification/bmc/History.cpp",
            "verification/history.json",
        ],
    )


def validate(item):
    """Reject incomplete claims before resolving any references."""
    keys = "statement owner requirement guarantee scope method bounds revision evidence tool trusted excluded invalidation"
    records.require(records.strings(item[key] for key in keys.split()), "metadata")
    records.require(item["kind"] in KINDS, "kind")
    records.require(item["arithmetic"] in {"real", "exact", "floating"}, "arithmetic")
    records.require(re.fullmatch("[0-9a-f]{40}", item["revision"]), "revision")
    pins = item["pins"]
    records.require(f"{item['owner']}/{item['requirement']}" in pins, "catalogue")
    records.require(item["implementation"] in pins, "implementation")
    records.require(item["evidence"].split("#")[0] in pins, "evidence")
    records.require(records.strings(pins.values()), "versions")
    records.require(item["assumptions"], "assumptions")
    for premise in item["assumptions"]:
        records.require(records.strings([premise["requires"]]), "premise")
        records.require(
            set(premise)
            in (
                {"requires", "checked"},
                {"requires", "upstream", "version"},
                {"requires"},
            ),
            "discharge",
        )


def link(name, item):
    """Bind one assumption to a particular guarantee and evidence revision."""
    return {
        "requires": item["guarantee"],
        "upstream": name,
        "version": fingerprint(item),
    }


def local(item, current):
    """Check all expiry causes without changing the recorded outcome."""
    issues = [
        ("stale", [key])
        for key, value in item["pins"].items()
        if current.get(key) != value
    ]
    result = item["result"]
    if result == "failed":
        issues.append(("contradicted", ["failed"]))
    elif result not in SUCCESS:
        issues.append(("unknown", [result]))
    for premise in item["assumptions"]:
        if "upstream" not in premise and premise.get("checked") is not True:
            status = "contradicted" if premise.get("checked") is False else "unknown"
            issues.append((status, [premise["requires"]]))
    return issues


def target_valid(target):
    """Require one explicit observable and a finite non-negative error limit."""
    fields = {"observable", "unit", "domain", "norm", "method"}
    if not isinstance(target, dict) or set(target) != fields | {"tolerance"}:
        return False
    limit = target["tolerance"]
    if type(limit) is int:
        return limit >= 0 and records.strings(target[k] for k in fields)
    return (
        type(limit) is float
        and math.isfinite(limit)
        and limit >= 0
        and records.strings(target[k] for k in fields)
    )


def numerical(item, upstream, current):
    """Bind a floating claim to an independently indexed numerical result."""
    if upstream["kind"] != "numerical" or upstream["arithmetic"] != "floating":
        return False
    target = item.get("measurement")
    if not target_valid(target) or not target_valid(upstream.get("measurement")):
        return False
    keys = (
        "owner",
        "implementation",
        "revision",
        "scope",
        "bounds",
        "requirement",
        "measurement",
        "guarantee",
    )
    path = item["implementation"]
    evidence = upstream["evidence"]
    return (
        all(item[k] == upstream[k] for k in keys)
        and target["method"] == upstream["method"]
        and item["pins"][path] == upstream["pins"][path]
        and evidence != item["evidence"]
        and current.get("measurement:" + evidence) == fingerprint(upstream)
    )


def dependencies(item, graph, visit, current):
    """Preserve each upstream path, even when several causes coincide."""
    issues = []
    measured = False
    for premise in item["assumptions"]:
        if "upstream" not in premise:
            continue
        name = premise["upstream"]
        if name not in graph:
            issues.append(("unknown", [name]))
            continue
        target = graph[name]
        if fingerprint(target) != premise["version"]:
            issues.append(("stale", [name, "version"]))
        if target["guarantee"] != premise["requires"]:
            issues.append(("contradicted", [name, "guarantee"]))
        issues.extend(visit(name))
        measured |= numerical(item, target, current)
    floating = item.get("floating_claim") or item["arithmetic"] == "floating"
    if item["kind"] == "mathematical" and floating and not measured:
        issues.append(("unknown", ["floating bound"]))
    return issues


def review(graph, current):
    """Return independent verdicts and complete paths for this review only."""
    for item in graph.values():
        validate(item)
    active = set()
    cache = {}

    def visit(name):
        """Resolve a directed graph without accepting circular justification."""
        if name in active:
            return [("unknown", [name, "cycle"])]
        if name not in cache:
            active.add(name)
            item = graph[name]
            issues = local(item, current) + dependencies(item, graph, visit, current)
            cache[name] = [(state, [name, *path]) for state, path in issues]
            active.remove(name)
        return cache[name]

    report = {}
    for name, item in graph.items():
        issues = visit(name)
        causes = {state for state, _ in issues}
        priority = ("stale", "contradicted", "unknown")
        verdict = next((state for state in priority if state in causes), item["result"])
        report[name] = {"verdict": verdict, "issues": issues}
    return report


def publishable(report, required):
    """Hold publication if any required result is missing or unresolved."""
    return bool(required) and all(
        report.get(name, {}).get("verdict") in SUCCESS for name in required
    )
