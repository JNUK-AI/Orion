"""Local append-only simulation revisions with an atomic effect ledger."""

import json

from assurance import fingerprint
from records import require, unique


class Journal:
    """Install data-only checkpoints on the same connection as the host revision."""

    def __init__(self, db):
        """Create both tables outside any transaction with durable local commits."""
        require(not db.in_transaction, "active writer")
        self.db = db
        db.execute("PRAGMA synchronous=FULL")
        db.executescript("""
            CREATE TABLE IF NOT EXISTS snapshots(
                run TEXT NOT NULL, ordinal INTEGER NOT NULL,
                digest TEXT PRIMARY KEY, body TEXT NOT NULL, UNIQUE(run, ordinal));
            CREATE TABLE IF NOT EXISTS installed(
                run TEXT PRIMARY KEY, ordinal INTEGER NOT NULL, digest TEXT NOT NULL);
        """)

    def read(self, run):
        """Verify the chain in one read snapshot and stop before the first damaged row."""
        result = dict(head=None, ordinal=0, state=None, effects={}, status="complete")
        rows = self.db.execute(
            """SELECT i.ordinal,i.digest,s.ordinal,s.digest,s.body
               FROM (SELECT ? AS run) query
               LEFT JOIN installed i ON i.run=query.run
               LEFT JOIN snapshots s ON s.run=query.run ORDER BY s.ordinal""",
            (run,),
        )
        for limit, tip, index, digest, raw in rows:
            if limit is None and index is None:
                return result
            try:
                require(index == result["ordinal"] + 1 and index <= limit, "gap")
                if index == limit:
                    require(digest == tip, "head")
                body = json.loads(raw, object_pairs_hook=unique)
                require(fingerprint(body) == digest, "digest")
                require("state" in body, "missing state")
                require(body["format"] == "checkpoint/1" and body["run"] == run, "run")
                require(
                    body["ordinal"] == index and body["parent"] == result["head"],
                    "parent",
                )
                require(
                    not result["effects"].keys() & body["effects"].keys(),
                    "duplicate effect",
                )
            except (KeyError, TypeError, ValueError, AttributeError):
                result["status"] = "corrupt"
                return result
            result.update(head=digest, ordinal=index, state=body["state"])
            result["effects"].update(body["effects"])
            result["status"] = "complete" if index == limit else "corrupt"
        return result

    def stage(self, run, parent, state, effects):
        """Stage under the caller's transaction. Commit or roll back on context exit."""
        require(self.db.isolation_level is not None, "automatic commit")
        if not self.db.in_transaction:
            self.db.execute("BEGIN IMMEDIATE")
        current = self.read(run)
        require(current["status"] == "complete", "corrupt journal")
        require(current["head"] == parent, "stale parent")
        require(all(isinstance(key, str) and key for key in effects), "effect key")
        additions = {fingerprint([run, key]): key for key in effects}
        require(len(additions) == len(effects), "duplicate effect")
        require(not additions.keys() & current["effects"].keys(), "duplicate effect")
        index = current["ordinal"] + 1
        body = dict(
            format="checkpoint/1",
            run=run,
            ordinal=index,
            parent=parent,
            effects=additions,
            state=state,
        )
        digest = fingerprint(body)
        self.db.execute(
            "INSERT INTO snapshots VALUES(?,?,?,?)",
            (run, index, digest, json.dumps(body, allow_nan=False)),
        )
        self.db.execute(
            "INSERT OR REPLACE INTO installed VALUES(?,?,?)", (run, index, digest)
        )
        saved = self.read(run)
        require(
            saved["status"] == "complete" and saved["head"] == digest, "installation"
        )
        return digest
