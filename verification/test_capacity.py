"""Require complete local capacity evidence and test failure boundaries."""

import unittest
from capacity import assess, frontier, divergence

LIMITS = dict(memory=100, latency=2, storage=50, queue=4, recovery=1, throughput=1)


class Capacity(unittest.TestCase):
    """Exercise exact limits, invalid evidence and loss of support."""

    def test_limits(self):
        """All limits are inclusive and throughput is a minimum."""
        row = LIMITS.copy()
        del row["throughput"]
        self.assertEqual(assess(2, row, LIMITS | dict(throughput=2)), ["throughput"])
        self.assertEqual(assess(2, row, LIMITS), [])
        for key in row:
            wrong = row | {key: row[key] + 1}
            self.assertIn(key, assess(2, wrong, LIMITS))
        for value in (None, True, float("nan"), float("inf"), -1):
            with self.assertRaisesRegex(ValueError, "measurement"):
                assess(2, row | dict(memory=value), LIMITS)
        with self.assertRaisesRegex(ValueError, "inventory"):
            assess(2, {}, LIMITS)

    def test_stop(self):
        """A later success cannot restore support above a missed deadline."""
        rows = {2: [], 4: ["latency"], 6: []}
        self.assertEqual(frontier([2, 4, 6], rows), dict(supported=[2], saturation=4))
        with self.assertRaisesRegex(ValueError, "inventory"):
            frontier([2, 4], {2: []})

    def test_first(self):
        """Return the earliest mismatch even for truncated traces."""
        self.assertEqual(divergence([1, 2, 3], [1, 3, 4]), 1)
        self.assertEqual(divergence([1, 2], [1]), 1)
        self.assertIsNone(divergence([1], [1]))
        with self.assertRaisesRegex(ValueError, "empty"):
            divergence([], [])


if __name__ == "__main__":
    unittest.main()
