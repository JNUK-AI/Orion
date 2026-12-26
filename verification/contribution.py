"""Validate small, data-only contributions and resolve dependency graphs."""

import json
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


def load_package(stream):
    """Read at most one byte past the admission limit from a binary file."""
    return decode(stream.read(LIMIT + 1))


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
