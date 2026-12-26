"""Transfer a cone between the real editor and player without project extensions."""

from contextlib import ExitStack
import json
import select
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

    def test_writers(self):
        """Start both editors before either session can publish."""
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            alias = root / "alias"
            alias.symlink_to(root, target_is_directory=True)
            path = root / "scene.world"
            paths = [path, alias / path.name]
            self.race(paths, ["First", "Second"])
            self.assertEqual(path.stat().st_mode & 0o777, 0o600)
            path.chmod(0o640)
            self.race(paths, ["Third", "Fourth"])
            self.assertEqual(path.stat().st_mode & 0o777, 0o640)

    def race(self, paths, names):
        """Launch two real processes and hold their independent drafts."""
        with ExitStack() as stack:
            editors = [
                stack.enter_context(
                    subprocess.Popen(
                        [EDITOR, "--mcp-headless", path],
                        text=True,
                        stdin=subprocess.PIPE,
                        stdout=subprocess.PIPE,
                    )
                )
                for path in paths
            ]
            for process, name in zip(editors, names, strict=True):
                process.stdin.write(Path(__file__).with_name("handshake.jsonl").read_text())
                process.stdin.flush()
                self.assertEqual(self.reply(process)["id"], 1)
                self.send(process, 2, call("edit", edits=[dict(op="create", name=name)]))
                self.assertFalse(self.reply(process)["result"]["isError"])
            for process in editors:
                self.send(process, 3, call("save"))
            replies = [self.reply(process)["result"] for process in editors]
            failures = [reply["isError"] for reply in replies]
            self.assertEqual(sum(failures), 1)
            loser = failures.index(True)
            self.assertIn("conflict", str(replies[loser]).lower())
            self.send(editors[loser], 4, call("inspect"))
            draft = self.reply(editors[loser])["result"]["content"][0]["text"]
            self.assertIn(names[loser], draft)
            self.assertIn(names[1 - loser], paths[0].read_text())
            self.assertNotIn(names[loser], paths[0].read_text())

    @staticmethod
    def send(process, index, request):
        """Flush a request without waiting for the other writer."""
        method, params = request
        line = dict(jsonrpc="2.0", id=index, method=method, params=params)
        process.stdin.write(json.dumps(line) + "\n")
        process.stdin.flush()

    @staticmethod
    def reply(process):
        """Read a single flushed response or terminate a stalled client."""
        if not select.select([process.stdout], [], [], 25)[0]:
            process.kill()
            raise TimeoutError("Editor response timeout")
        return json.loads(process.stdout.readline())

    def test_migration(self):
        """Use a retained v2 baseline across two fresh paths and sessions."""
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            legacy = root / "legacy.world"
            migrated = root / "current.world"
            retry = root / "retry.world"
            output = root / "export.world"
            edit = call("edit", edits=[dict(op="create", name="Station")])
            exchange(EDITOR, legacy, [edit, call("save")])
            original = legacy.read_bytes()
            subprocess.run([EDITOR, "--migrate", legacy, migrated], check=True)
            subprocess.run([EDITOR, "--migrate", legacy, retry, migrated], check=True)
            self.assertEqual(migrated.read_bytes(), retry.read_bytes())
            self.assertEqual(original, legacy.read_bytes())
            first = self.inspect_object(migrated)
            second = self.inspect_object(retry)
            self.assertEqual(first["id"], second["id"])
            self.assertEqual(first["worldFrame"], "local/unlocated")
            self.assertEqual(first["objectId"], second["objectId"])
            self.assertNotEqual(first["generation"], second["generation"])
            self.assertRegex(first["objectId"], "^[0-9a-f]{32}$")
            subprocess.run([PLAYER, "--smoke", migrated], check=True, timeout=25)
            report = subprocess.check_output(
                [EDITOR, "--export-v1", migrated, output], text=True
            )
            self.assertIn("allocator", report)
            legacy_object = self.inspect_object(output)
            self.assertNotIn("objectId", legacy_object)
            self.assertEqual(legacy_object["worldFrame"], "local/unlocated")

    @staticmethod
    def inspect_object(path):
        """Read one object through an isolated control session."""
        reply = exchange(EDITOR, path, [call("inspect")])[0]
        return json.loads(reply["content"][0]["text"])["entities"][0]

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
