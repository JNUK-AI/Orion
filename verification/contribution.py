"""Validate small, data-only contributions and resolve dependency graphs."""

import hashlib
import json
import re
from graphlib import TopologicalSorter

from records import require, strings, unique

LIMIT = 65536


def inspect_value(value, depth=0):
    """Accept bounded containers, plain text, flags and exact signed integers."""
    require(depth <= 10, "depth")
    if isinstance(value, dict):
        require(len(value) <= 128, "field count")
        for key, child in value.items():
            inspect_value(key, depth + 1)
            inspect_value(child, depth + 1)
    elif isinstance(value, list):
        require(len(value) <= 128, "item count")
        for child in value:
            inspect_value(child, depth + 1)
    elif isinstance(value, str):
        require(value.isprintable() and len(value) <= 512, "text")
    else:
        require(isinstance(value, int) and -(2**63) <= value < 2**63, "integer")


def decode(raw):
    """Reject shadow keys, malformed text and unsupported JSON values."""
    require(isinstance(raw, bytes) and len(raw) <= LIMIT, "size")
    try:
        data = json.loads(raw.decode("utf-8"), object_pairs_hook=unique)
    except RecursionError as error:
        raise ValueError("depth") from error
    require(isinstance(data, dict) and data, "object")
    inspect_value(data)
    return data


def load_package(stream, installed=()):
    """Resolve each optional declaration against host capabilities before intake."""
    packet = decode(stream.read(LIMIT + 1))
    required = packet.get("requires", [])
    require(isinstance(required, list) and strings(required), "capability list")
    require(len(required) == len(set(required)), "duplicate capability")
    for key in required:
        require(
            re.fullmatch(r"(module|schema):[a-z0-9._-]+/[1-9][0-9]*", key),
            "invalid capability",
        )
        require(key in installed, "missing capability")
    return packet


def check_review(contributor, reviewer, policy):
    """Require separate authenticated principals under the supplied local grants."""
    require(strings([contributor, reviewer]), "principal")
    require(contributor in policy["contributors"], "permission revoked")
    require(reviewer in policy["reviewers"], "reviewer")
    require(reviewer != contributor, "self approval")


def review_rule(version, sources):
    """Identify a version and the exact implementation files by logical role."""
    require(strings([version]) and sources and strings(sources), "rule inputs")
    digests = {
        role: hashlib.sha256(path.read_bytes()).hexdigest()
        for role, path in sources.items()
    }
    encoded = json.dumps([version, digests], sort_keys=True).encode()
    return version + "@" + hashlib.sha256(encoded).hexdigest()


def require_rule(recorded, active):
    """Reject missing or obsolete comparison identities before publication."""
    require(strings([active]) and recorded == active, "stale comparison rule")


def matches_source(row, key, instant):
    """Match a complete source key at a half-open cut in ordered source dates."""
    identity = tuple(row.get(field) for field in ("provider", "dataset", "feature"))
    return (
        all(isinstance(item, str) and item for item in identity)
        and identity == key
        and row["start"] <= instant
        and (not row["end"] or instant < row["end"])
    )


def join_selections(rows):
    """Remove redundant boundaries from ordered intervals without losing lineage."""
    result = []
    for start, end, item in rows:
        require(start < end, "empty interval")
        require(not result or result[-1][1] <= start, "overlap")
        if result and result[-1][1] == start and result[-1][2] == item:
            result[-1][1] = end
        else:
            result.append([start, end, item])
    return result


def closure(graph):
    """Include each node itself and reject cycles, duplicate edges and missing inputs."""
    require(
        isinstance(graph, dict) and 0 < len(graph) <= 256 and strings(graph), "nodes"
    )
    for inputs in graph.values():
        require(
            isinstance(inputs, list) and len(inputs) <= 128 and strings(inputs), "edges"
        )
        require(
            len(set(inputs)) == len(inputs) and set(inputs) <= graph.keys(),
            "references",
        )
    result = {}
    for name in TopologicalSorter(graph).static_order():
        result[name] = {name}.union(*(result[key] for key in graph[name]))
    return result


def source_closure(graph, direct):
    """Resolve source requirements from the full graph, independent of cached products."""
    lineage = closure(graph)
    require(direct.keys() == lineage.keys(), "incomplete source inventory")
    for node, inputs in direct.items():
        require(isinstance(inputs, set) and strings(inputs), "source identifiers")
        require(inputs or graph[node], "unresolved source")
    return {
        node: sorted({key for parent in ancestors for key in direct[parent]})
        for node, ancestors in lineage.items()
    }
