"""Evaluate complete local measurements against declared limits."""

import math
from records import require

METRICS = {"memory", "latency", "storage", "queue", "recovery"}


def positive(value):
    """Accept only finite positive real measurements and limits."""
    return type(value) in (int, float) and math.isfinite(value) and value > 0


def assess(load, metrics, limits):
    """List every missed bound and derive throughput from measured elapsed time."""
    require(type(load) is int and load > 0, "load")
    require(
        set(metrics) == METRICS and set(limits) == METRICS | {"throughput"}, "inventory"
    )
    require(all(map(positive, limits.values())), "limits")
    require(
        all(
            positive(v) or (type(v) is int and v == 0 and k == "queue")
            for k, v in metrics.items()
        ),
        "measurement",
    )
    misses = sorted(k for k, v in metrics.items() if v > limits[k])
    if load / metrics["latency"] < limits["throughput"]:
        misses.append("throughput")
    return misses


def frontier(loads, rows):
    """Stop at the first failed step even if larger trials succeed."""
    require(
        loads and list(loads) == sorted(set(loads)) and set(rows) == set(loads),
        "inventory",
    )
    require(all(isinstance(v, list) for v in rows.values()), "verdict")
    supported = []
    for load in loads:
        if rows[load]:
            return dict(supported=supported, saturation=load)
        supported.append(load)
    return dict(supported=supported, saturation=None)


def divergence(expected, actual):
    """Locate the first unequal or missing sample, indexed from zero."""
    require(expected, "empty baseline")
    for index, (left, right) in enumerate(zip(expected, actual)):
        if left != right:
            return index
    return None if len(expected) == len(actual) else min(len(expected), len(actual))
