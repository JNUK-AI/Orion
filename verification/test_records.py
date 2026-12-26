"""Test the private version 1 corpus and proposed assurance records."""

import hashlib
import unittest
from pathlib import Path

import records

ROOT = Path(__file__).resolve().parents[1]


class ArchitectureTests(unittest.TestCase):
    """Check old inputs independently of the current writer."""

    def test_corpus(self):
        """Use the demo in place so that the project retains ownership."""
        entries = (ROOT / "tests/legacy.sha256").read_text().splitlines()
        self.assertEqual(len(entries), 4)
        for entry in entries:
            digest, path = entry.split("  ")
            self.assertEqual(
                hashlib.sha256((ROOT / path).read_bytes()).hexdigest(), digest, path
            )

    def test_claim(self):
        """Reject changes to the schema, scope or evidence locator."""
        claim = records.read(ROOT / "verification/history.json")
        records.claim(claim, ROOT)
        self.assertEqual(claim["requirement"], "R02")
        invalid = records.read(ROOT / "verification/invalid-claim.json")
        for example in (
            invalid,
            claim | {"schema": "claim/2"},
            claim | {"scope": ""},
            claim | {"evidence": "../unknown"},
        ):
            with self.assertRaises(ValueError):
                records.claim(example, ROOT)


if __name__ == "__main__":
    unittest.main()
