"""Transfer a cone between the real editor and player without project extensions."""

import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


def call(name, **arguments):
    """Build a single tool request."""
    return "tools/call", {"name": "orion_" + name, "arguments": arguments}


def exchange(editor, path, requests):
    """Run one control session and decode the ordered tool replies."""
    lines = Path(__file__).with_name("handshake.jsonl").read_text().splitlines()
    for index, (method, params) in enumerate(requests, start=2):
        lines.append(
            json.dumps(dict(jsonrpc="2.0", id=index, method=method, params=params))
        )
    process = subprocess.run(
        [editor, "--mcp-headless", path],
        text=True,
        input="\n".join(lines) + "\n",
        capture_output=True,
        timeout=25,
    )
    if process.returncode:
        raise RuntimeError(process.stderr)
    replies = [json.loads(line) for line in process.stdout.splitlines()]
    if [reply["id"] for reply in replies] != list(range(1, len(requests) + 2)):
        raise ValueError("Unexpected reply sequence")
    return [reply["result"] for reply in replies[1:]]


class Authoring(unittest.TestCase):
    """Check real host boundaries with a fresh writable directory."""

    def test_handoff(self):
        """Inspect a reloaded cone before and after an edit and undo."""
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "scene.world"
            create = dict(op="create", name="Cone", light={"halfAngle": 30})
            first = exchange(EDITOR, path, [call("edit", edits=[create]), call("save")])
            self.assertFalse(any(item["isError"] for item in first))
            self.check_edits(path)
            self.assertIn("halfAngle: 30", path.read_text())
            self.assertIn("intensity: 8", path.read_text())
            subprocess.run([PLAYER, "--smoke", path], check=True, timeout=25)

    def check_edits(self, path):
        """Verify old clients and negotiated inspection in one session."""
        inspect = call("inspect", lightSchema="orion.light/1")
        edit = dict(op="update", id=1, light={"halfAngle": 180})
        change = dict(op="update", id=1, light={"intensity": 8})
        bad = dict(op="update", id=1, light={"halfAngle": 90})
        requests = [
            call("inspect"),
            inspect,
            call("edit", edits=[edit], dryRun=True),
            inspect,
            call("edit", edits=[edit]),
            inspect,
            call("history", action="undo"),
            call("edit", edits=[change]),
            call("edit", edits=[bad]),
            inspect,
            call("save"),
        ]
        replies = exchange(EDITOR, path, requests)
        self.assertEqual(
            [i for i, reply in enumerate(replies) if reply["isError"]], [8]
        )

        def lamp(index):
            """Decode the single entity in an inspection result."""
            return json.loads(replies[index]["content"][0]["text"])["entities"][0][
                "light"
            ]

        self.assertEqual(set(lamp(0)), {"color", "intensity"})
        self.assertEqual(
            [lamp(i)["halfAngle"] for i in (1, 3, 5, 9)], [30, 30, 180, 30]
        )

    def test_unavailable(self):
        """Fail before entity resolution even when a client requests a save."""
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "unknown.world"
            data = b"version: 1\nrequires: [module:absent/1]\nentities: [{}]\n"
            path.write_bytes(data)
            with self.assertRaisesRegex(RuntimeError, "module:absent/1"):
                exchange(EDITOR, path, [call("save")])
            self.assertEqual(path.read_bytes(), data)


if __name__ == "__main__":
    EDITOR, PLAYER = sys.argv[1:]
    unittest.main(argv=sys.argv[:1])
