"""Test the private version 1 corpus and proposed assurance records."""

import hashlib
import sqlite3
import tempfile
import unittest
from pathlib import Path

import records

ROOT = Path(__file__).resolve().parents[1]


class ArchitectureTests(unittest.TestCase):
    """Check old inputs independently of the current writer."""

    def test_revision(self):
        """Reject stale effect writers and identify the last complete state."""
        from checkpoints import Journal

        with tempfile.TemporaryDirectory() as directory:
            db = sqlite3.connect(Path(directory) / "history.db")
            self.addCleanup(db.close)
            history = Journal(db)
            with db:
                first = history.stage("case", None, {"tick": 0}, [])
            with db:
                second = history.stage("case", first, {"tick": 1}, ["send"])
            with self.assertRaisesRegex(ValueError, "stale parent"), db:
                history.stage("case", first, {"tick": 1}, ["send"])
            with self.assertRaisesRegex(ValueError, "duplicate effect"), db:
                history.stage("case", second, {"tick": 2}, ["send"])
            self.assertEqual(history.read("case")["head"], second)
            with db:
                db.execute("UPDATE snapshots SET body='{}' WHERE digest=?", (second,))
            report = history.read("case")
            self.assertEqual(report["head"], first)
            self.assertEqual(report["status"], "corrupt")
            self.assertEqual(report["state"], {"tick": 0})
            with self.assertRaisesRegex(ValueError, "corrupt"), db:
                history.stage("case", first, {"tick": 3}, [])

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
