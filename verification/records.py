"""Offline validators for the three proposed Phase A review records."""

import hashlib
import json
import re
from datetime import date


def unique(pairs):
    """Preserve exactly one value per field."""
    result = dict(pairs)
    if len(result) != len(pairs):
        raise ValueError("duplicate field")
    return result


def read(path):
    """Load a record without accepting shadow fields."""
    return json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=unique)


def require(condition, reason):
    """Reject malformed or inconsistent examples."""
    if not condition:
        raise ValueError(reason)


def strings(values):
    """Check non-empty textual identifiers."""
    return all(isinstance(value, str) and value.strip() for value in values)


def fields(record, schema, names, arrays=""):
    """Enforce closed versioned records with distinct textual list members."""
    keys = names.split() + ["schema"]
    require(
        isinstance(record, dict) and set(record) == set(keys + arrays.split()), schema
    )
    require(record["schema"] == schema and strings(record[key] for key in keys), schema)
    for key in arrays.split():
        items = record[key]
        require(
            isinstance(items, list)
            and strings(items)
            and len(set(items)) == len(items),
            key,
        )


def interval(record):
    """Interpret both dates as a half-open interval."""
    start, end = (date.fromisoformat(record[key]) for key in ("start", "end"))
    require(start < end, "validity")
    return start, end


def mapping(record):
    """Check one candidate mapping without selecting an identity."""
    fields(
        record,
        "mapping/1",
        "namespace source feature start end object representation decision",
        "predecessors candidates",
    )
    interval(record)
    require(record["object"] not in record["predecessors"], "cycle")
    require(record["object"] in record["candidates"], "candidate")
    decision = record["decision"]
    require(decision in ("matched", "disputed"), "decision")
    require((decision == "disputed") == (len(record["candidates"]) > 1), "dispute")


def claim(record, root):
    """Resolve a bounded claim against its owning project and evidence."""
    fields(
        record,
        "claim/1",
        "id requirement owner guarantee scope method bounds revision result evidence",
        "assumptions dependencies",
    )
    require(record["assumptions"] and record["dependencies"], "missing premises")
    require(re.fullmatch("[0-9a-f]{40}", record["revision"]), "revision")
    require(record["result"] in ("passed", "failed", "unevaluated"), "result")
    require(record["owner"] in ("Orion", "Resolution"), "owner")
    for dependency in record["dependencies"]:
        local = (root / dependency).resolve()
        require(local.is_relative_to(root) and local.is_file(), "dependency")
    model = (root / "model" / (record["owner"] + ".sysml")).read_text()
    require(f"requirement <{record['requirement']}>" in model, "requirement")
    path, _, marker = record["evidence"].partition("#")
    source = (root / path).resolve()
    require(source.is_relative_to(root) and source.is_file(), "evidence")
    require(marker and marker in source.read_text(), "evidence marker")


def digest(packet):
    """Hash compact sorted JSON with only the digest itself omitted."""
    body = dict(packet["contribution"])
    body.pop("digest", None)
    encoded = json.dumps(
        packet | {"contribution": body}, sort_keys=True, separators=(",", ":")
    )
    return hashlib.sha256(encoded.encode()).hexdigest()


def review(packet, root):
    """Return independent review holds. A valid packet grants no publication rights."""
    require(set(packet) == {"mapping", "claim", "contribution"}, "packet")
    item = packet["mapping"]
    mapping(item)
    claim(packet["claim"], root)
    change = packet["contribution"]
    fields(
        change,
        "contribution/1",
        "id digest parent contributor region start end method",
        "sources cleared uncleared changes overrides claims",
    )
    require(re.fullmatch("[0-9a-f]{64}", change["parent"]), "parent")
    start, end = interval(change)
    left, right = interval(item)
    require(left <= start and end <= right, "coverage")
    cleared, pending = set(change["cleared"]), set(change["uncleared"])
    require(
        cleared.isdisjoint(pending) and cleared | pending == set(change["sources"]),
        "rights",
    )
    require(item["source"] in change["sources"], "source")
    require(item["representation"] in change["changes"], "change")
    require(packet["claim"]["id"] in change["claims"], "claim")
    require(change["digest"] == digest(packet), "digest")
    holds = set()
    if item["decision"] == "disputed":
        holds.add("identity")
    if pending:
        holds.add("rights")
    return holds
