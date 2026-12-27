"""Compare real editor inventories on Linux without saving the project."""

import hashlib
import json
import os
from pathlib import Path
import select
import subprocess
import sys
import tempfile
from records import require, unique
from capacity import divergence

HELLO = Path(__file__).resolve().parents[1] / "tests/handshake.jsonl"


def inspect(process):
    """Read two ordered replies and retain the complete entity inventory."""
    process.stdin.write(HELLO.read_bytes())
    process.stdin.flush()
    reply = receive(process)
    require(reply["id"] == 1 and "result" in reply, "initialisation")
    params = dict(name="orion_inspect", arguments={})
    request = dict(jsonrpc="2.0", id=2, method="tools/call", params=params)
    process.stdin.write((json.dumps(request) + "\n").encode())
    process.stdin.flush()
    result = receive(process)
    require(result["id"] == 2 and not result["result"]["isError"], "inspection")
    scene = json.loads(result["result"]["content"][0]["text"], object_pairs_hook=unique)
    entities = scene["entities"]
    require(entities and scene["count"] == len(entities), "inventory")
    return [{k: v for k, v in row.items() if k != "generation"} for row in entities]


def receive(process):
    """Reject a missing or malformed editor reply."""
    require(select.select([process.stdout], [], [], 180)[0], "editor timeout")
    line = process.stdout.readline()
    if not line:
        raise RuntimeError(f"editor closed before reply: {process.poll()}")
    return json.loads(line, object_pairs_hook=unique)


def observe(editor, world, visible, environment):
    """Close only this probe's visible window after a successful inspection."""
    command = [editor, "--mcp" if visible else "--mcp-headless", world]
    with tempfile.TemporaryFile() as errors:
        with subprocess.Popen(
            command,
            env=environment,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=errors,
        ) as process:
            try:
                entities = inspect(process)
                process.stdin.close()
                if visible:
                    process.terminate()
                require(process.wait(timeout=60) == 0, "editor exit")
            finally:
                if process.poll() is None:
                    process.kill()
                errors.seek(0)
                log = errors.read().decode()
                print(log, file=sys.stderr)
    renderer = next(row for row in log.splitlines() if row.startswith("Renderer: "))
    return renderer, entities


def compare(editor, world, hardware):
    """Match off-screen software against an accelerated visible reference."""
    software = os.environ | dict(SDL_VIDEODRIVER="offscreen", LIBGL_ALWAYS_SOFTWARE="1")
    original = world.read_bytes()
    soft, hidden = observe(editor, world, False, software)
    require("llvmpipe" in soft, "software renderer")
    native, shown = observe(editor, world, True, os.environ.copy())
    require(
        hardware and hardware in native and "llvmpipe" not in native,
        "hardware renderer",
    )
    require(world.read_bytes() == original, "changed project")
    visible_soft, second = observe(
        editor, world, True, os.environ | dict(LIBGL_ALWAYS_SOFTWARE="1")
    )
    hidden_gpu, third = observe(editor, world, False, os.environ.copy())
    require(visible_soft == soft and hidden_gpu == native, "renderer change")
    require(world.read_bytes() == original, "changed project")
    mismatches = [divergence(hidden, rows) for rows in (second, third, shown)]
    first = min((index for index in mismatches if index is not None), default=None)
    payload = json.dumps(hidden, sort_keys=True).encode()
    print(
        json.dumps(
            dict(
                software=soft,
                hardware=native,
                entities=len(hidden),
                first=first,
                world=hashlib.sha256(original).hexdigest(),
                inventory=hashlib.sha256(payload).hexdigest(),
            )
        )
    )
    require(first is None, "inventory mismatch")


if __name__ == "__main__":
    compare(sys.argv[1], Path(sys.argv[2]), sys.argv[3])
