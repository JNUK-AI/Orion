"""Exercise bounded package decoding and shared ancestors."""

import unittest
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
