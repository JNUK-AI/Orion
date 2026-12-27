"""Exercise bounded package decoding and shared ancestors."""

import io
import unittest
import contribution
from contribution import decode, closure


class InputTests(unittest.TestCase):
    """Keep validation independent of regional policy."""

    def test_reader(self):
        """Reject shadow fields, excessive input and non-integer quantities."""
        for raw in (
            b'{"a":1,"a":2}',
            b'{"a":NaN}',
            b'{"a":1.1}',
            b" " * 65537,
            b"[" * 1200 + b"]" * 1200,
            b"{}",
            b'{"k":999999999999999999999}',
        ):
            with self.assertRaises(ValueError):
                decode(raw)
        self.assertEqual(decode(b'{"a":1}'), {"a": 1})

    def test_capabilities(self):
        """A package cannot supply its own implementation."""
        for raw in (
            b'{"requires":["./plugin.so"]}',
            b'{"requires":["module:unknown/1"]}',
        ):
            with self.assertRaisesRegex(ValueError, "capability"):
                contribution.load_package(io.BytesIO(raw))

        known = b'{"requires":["schema:local/1"]}'
        packet = contribution.load_package(io.BytesIO(known), {"schema:local/1"})
        self.assertEqual(packet, decode(known))
        with self.assertRaisesRegex(ValueError, "duplicate capability"):
            contribution.load_package(io.BytesIO(b'{"requires":["a","a"]}'))

    def test_principals(self):
        """Even a principal with both grants cannot approve its own change."""
        policy = dict(contributors={"writer": []}, reviewers=["writer", "other"])
        contribution.check_review("writer", "other", policy)
        with self.assertRaisesRegex(ValueError, "self approval"):
            contribution.check_review("writer", "writer", policy)
        with self.assertRaisesRegex(ValueError, "reviewer"):
            contribution.check_review("writer", "unknown", policy)
        with self.assertRaisesRegex(ValueError, "permission revoked"):
            contribution.check_review("other", "writer", policy)

    def test_ancestors(self):
        """Retain indirect dependencies and fail on a missing source inventory."""
        graph = {"a": [], "b": ["a"], "c": ["a", "b"]}
        direct = {"a": {"x"}, "b": {"y"}, "c": set()}
        self.assertEqual(contribution.source_closure(graph, direct)["c"], ["x", "y"])
        with self.assertRaisesRegex(ValueError, "incomplete source inventory"):
            contribution.source_closure(graph, {"a": {"x"}})
        with self.assertRaisesRegex(ValueError, "unresolved source"):
            contribution.source_closure(graph, direct | {"a": set()})

    def test_closure(self):
        """Reject missing predecessors and cycles anywhere in the graph."""
        for graph in (
            {"x": ["y"]},
            {"x": ["x"]},
            {"a": [], "x": ["y"], "y": ["x"]},
            {"a": [], "b": ["a", "a"]},
        ):
            with self.assertRaises(ValueError):
                closure(graph)
        self.assertEqual(
            closure({"a": [], "b": ["a"], "c": ["a", "b"]})["c"], {"a", "b", "c"}
        )


if __name__ == "__main__":
    unittest.main()
