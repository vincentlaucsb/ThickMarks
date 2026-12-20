"""Regression tests for CalVer comparisons, push detection and package checks."""

import contextlib
import io
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import release


class CalVer(unittest.TestCase):
    def test_increment(self):
        self.assertTrue(release.bumped(None, "2026.12.20.0"))
        self.assertFalse(release.bumped("2026.12.20.0", "2026.12.20.0"))
        self.assertTrue(release.bumped("2026.9.30.1", "2026.10.1.0"))
        self.assertTrue(release.bumped("2026.12.20.9", "2026.12.20.10"))
        self.assertTrue(release.bumped("2026.12.31.12", "2027.1.1.0"))
        self.assertTrue(release.bumped("2028.2.28.0", "2028.2.29.0"))
        with self.assertRaises(ValueError):
            release.bumped("2026.12.20.10", "2026.12.20.9")

    def test_invalid_versions(self):
        for text in ("", "2026.12.20", "2026.12.20.01", "2026.02.20.0", "2026.2.29.0",
                     "2026.12.20.-1", "v2026.12.20.0", "2026.12.20.0\nversion=x"):
            with self.subTest(text=text), self.assertRaises(ValueError):
                release.parse_version(text)

    def decide(self, git_results, before="a" * 40):
        with tempfile.TemporaryDirectory() as temp:
            output = Path(temp) / "output"
            output.touch()
            with patch.dict(os.environ, GITHUB_OUTPUT=str(output)), \
                    patch.object(release, "git", side_effect=git_results), \
                    contextlib.redirect_stdout(io.StringIO()):
                release.plan(before, "2026.12.20.0")
            return output.read_text()

    def test_pushes(self):
        publish = "version=2026.12.20.0\n"
        self.assertEqual(self.decide([""], before="0" * 40), publish)
        self.assertEqual(self.decide(["", ""]), publish)
        self.assertEqual(self.decide(["VERSION", "2026.12.19.2", ""]), publish)
        self.assertEqual(self.decide(["VERSION", "2026.12.20.0"]), "")
        self.assertEqual(self.decide(["", "tag", "same", "same"]), "")
        with self.assertRaises(ValueError):
            self.decide(["", "tag", "other", "head"])


class Packaging(unittest.TestCase):
    def test_windows_smoke_test_uses_system_path(self):
        # Windows os.environ resolves mixed case, but its copy is an uppercase plain dict.
        class WindowsEnvironment(dict):
            def __getitem__(self, key):
                return super().__getitem__(key.upper())

        env = WindowsEnvironment(SYSTEMROOT="C:/Windows", PATH="dev/bin", QT_PLUGIN_PATH="dev/plugins")
        exe = Path("stage/bin/ThickMarks.exe")
        with patch.object(release.sys, "platform", "win32"), \
                patch.object(release.os, "environ", env), \
                patch.object(release.subprocess, "run") as launch:
            release.smoke_test(exe)
        child_env = launch.call_args.kwargs["env"]
        self.assertEqual(child_env["PATH"], os.path.join("C:/Windows", "System32"))
        self.assertNotIn("QT_PLUGIN_PATH", child_env)
        self.assertEqual(env["PATH"], "dev/bin")


if __name__ == "__main__":
    unittest.main()
