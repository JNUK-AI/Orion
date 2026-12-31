"""Verify the public headers that enter the documentation compiler."""

from pathlib import Path
import shlex
import subprocess
import tempfile
import tomllib
import unittest

ROOT = Path(__file__).resolve().parents[1]
CONFIG = tomllib.loads((ROOT / "vanguard.toml").read_text(encoding="utf-8"))["doxygen"]


def dependencies(root, profile):
    """Read the actual dependency paths for each translation unit in one profile."""
    flags = [flag.replace("{source_root}", str(root)) for flag in profile["flags"]]
    paths = set()
    for directory in profile["tu_dirs"]:
        for source in (root / directory).rglob("*.cpp"):
            command = [CONFIG["compiler"], *flags, "-M", "-MT", "unit", str(source)]
            output = subprocess.check_output(command, cwd=root, text=True)
            names = shlex.split(output.replace("\\\n", " "))[1:]
            paths.update((root / name).resolve() for name in names)
    return paths


def omitted(root, profiles):
    """Return the public headers outside the union of all compiler inputs."""
    headers = {path.resolve() for path in (root / "include").rglob("*")
               if path.suffix in {".h", ".hh", ".hpp", ".hxx", ".ipp", ".inl"}}
    if not headers:
        raise ValueError("Empty public header inventory")
    for profile in profiles:
        headers.difference_update(dependencies(root, profile))
    return sorted(str(path.relative_to(root)) for path in headers)


class HeaderInventory(unittest.TestCase):
    """Check the real project and a synthetic inventory with an inactive include."""

    def test_project(self):
        """Require every public header in the configured parser inputs."""
        self.assertEqual(omitted(ROOT, CONFIG["ast_profiles"]), [])

    def test_missing_and_transitive(self):
        """Ignore disabled directives and accept a real transitive dependency."""
        with tempfile.TemporaryDirectory(prefix="header fixture ") as directory:
            root = Path(directory).resolve()
            public = root / "include" / "example"
            public.mkdir(parents=True)
            (public / "sample.h").touch()
            wrapper = public / "wrapper.h"
            wrapper.write_text('#if 0\n#include "sample.h"\n#endif\n', encoding="utf-8")
            (root / "unit.cpp").write_text('#include <example/wrapper.h>\n', encoding="utf-8")
            profiles = [{"flags": ["-std=c++23", "-Iinclude"], "tu_dirs": ["."]}]
            self.assertEqual(omitted(root, profiles), ["include/example/sample.h"])
            wrapper.write_text('#include "sample.h"\n', encoding="utf-8")
            self.assertEqual(omitted(root, profiles), [])


if __name__ == "__main__":
    unittest.main()
