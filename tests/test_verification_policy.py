"""Check Orion's push gates and the freshness of verification executables."""

import os
from pathlib import Path
import subprocess
import sys
import tempfile
import tomllib
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
CONFIG = tomllib.loads((ROOT / "vanguard.toml").read_text(encoding="utf-8"))
sys.path.insert(0, str(ROOT / "tools/vanguard"))

from vanguard.build_cache import build_cached_object, is_build_cache_enabled, link_cached_binary


def compile_step(label, command, timeout):
    """Reject a failed compiler invocation before checking the resulting value."""
    subprocess.run(command, cwd=ROOT, check=True, timeout=timeout)
    return True


def build(section, target, arguments, builder):
    """Use the same cache decision and compiler as the configured verification gate."""
    settings = CONFIG[section]
    options = dict(enabled=is_build_cache_enabled(settings), rebuilt_any=False, label=section, timeout_s=15)
    command = [settings["compiler"], *map(str, arguments), "-o", str(target)]
    builder(command, target, options, compile_step)
    return subprocess.check_output([target], text=True).strip()


class VerificationPolicy(unittest.TestCase):
    """Exercise unchanged inputs and isolated changes to two different compiler inputs."""

    def test_standards_once(self):
        """Keep the independent commit gate and exactly one standards check during a push."""
        hooks = CONFIG["hooks"]
        self.assertIn("code-standards", hooks["pre_commit"]["gates"])
        self.assertIs(CONFIG["code_standards"]["enforce_in_sysml_verify"], True)
        push = hooks["pre_push"]["gates"]
        self.assertEqual(push.count("sysml-verify"), 1)
        self.assertNotIn("code-standards", push, "sysml-verify already runs code-standards")

    def setUp(self):
        """Keep all test artefacts in a disposable directory and exercise normal cache settings."""
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.enterContext(patch.dict(os.environ, CCACHE_DIR=str(self.root / "cache"), VANGUARD_NO_CACHE="0"))
        self.main = self.root / "main.cpp"
        self.main.write_text('#include <cstdio>\nint value(); int main() { std::printf("%d", value()); }\n')
        self.source = self.root / "value.cpp"
        self.target = self.root / "probe"

    def test_changed_library(self):
        """Relink a cached object when only the archive at the same path changes."""
        main = self.root / "main.o"
        member = self.root / "value.o"
        archive = self.root / "libvalue.a"
        compiler = CONFIG["coverage"]["compiler"]
        compile_step("main", [compiler, "-c", self.main, "-o", main], 15)
        for value in (11, 11, 22):
            self.source.write_text(f"int value() {{ return {value}; }}\n")
            compile_step("member", [compiler, "-c", self.source, "-o", member], 15)
            subprocess.run(["ar", "rcs", archive, member], check=True)
            actual = build("coverage", self.target, [main, archive], link_cached_binary)
            self.assertEqual(actual, str(value))

    def test_changed_secondary_source(self):
        """Recompile the other translation unit when the final source file stays unchanged."""
        for value in (11, 11, 22):
            self.source.write_text(f"int value() {{ return {value}; }}\n")
            actual = build("sanitisers", self.target, [self.source, self.main], build_cached_object)
            self.assertEqual(actual, str(value))


if __name__ == "__main__":
    unittest.main()
