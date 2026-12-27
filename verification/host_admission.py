"""Observe rejected project loads on Linux with an inert copy of a system library."""

import ctypes
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from records import require


def library():
    """Use a library already mapped into the running interpreter."""
    for line in Path("/proc/self/maps").read_text().splitlines():
        path = Path(line.split()[-1])
        if path.name == "libm.so.6" and path.is_file():
            return path
    raise RuntimeError("Missing system math library")


def opened(descriptor):
    """Read queued events without blocking on a host that refused the project."""
    try:
        events = os.read(descriptor, 4096)
    except BlockingIOError:
        return False
    require(len(events) >= 16, "incomplete watch event")
    return True


def probe(command, folder, descriptor, key):
    """Require the specific admission error before project mutation or library use."""
    scene = folder / "candidate.world"
    content = json.dumps(dict(version=1, requires=[key], entities=[]))
    scene.write_text(content)
    plugin = folder / "plugin.so"
    with plugin.open("rb") as stream:
        require(stream.read(4) == b"\x7fELF", "invalid library control")
    require(opened(descriptor) and not opened(descriptor), "inactive library watch")
    result = subprocess.run(
        [*command, scene], input="", text=True, capture_output=True, timeout=180
    )
    error = "Missing installed capability " + key
    require(not opened(descriptor), "opened bundled library")
    require(
        result.returncode == 1 and error in result.stderr,
        result.stderr or "wrong diagnostic",
    )
    require(
        scene.read_text() == content and set(folder.iterdir()) == {plugin, scene},
        "project changed",
    )
    print(command[0], key, "rejected without opening library")


def verify(editor, player):
    """Check both the registry name and a path-shaped request on both hosts."""
    libc = ctypes.CDLL(None, use_errno=True)
    with tempfile.TemporaryDirectory() as directory:
        folder = Path(directory)
        plugin = folder / "plugin.so"
        shutil.copyfile(library(), plugin)
        descriptor = libc.inotify_init1(os.O_NONBLOCK | os.O_CLOEXEC)
        require(descriptor >= 0, "watch unavailable")
        try:
            watch_open = 0x20
            require(
                libc.inotify_add_watch(descriptor, os.fsencode(plugin), watch_open)
                >= 0,
                "watch failed",
            )
            for command in ([editor, "--mcp-headless"], [player, "--smoke"]):
                for key in ("module:uninstalled/1", "./plugin.so"):
                    probe(command, folder, descriptor, key)
        finally:
            os.close(descriptor)


if __name__ == "__main__":
    verify(*sys.argv[1:])
