"""Regression tests for CalVer comparisons, push detection and package checks."""

import contextlib
import hashlib
import io
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import qt_sources as qt
import release
import updates


class CalVer(unittest.TestCase):
    def test_update_versions(self):
        for calver, semver in [("2026.1.2.0", "2026.102.0"), ("2026.9.30.10", "2026.930.10"),
                               ("2026.10.1.0", "2026.1001.0"), ("2028.2.29.3", "2028.229.3")]:
            self.assertEqual(updates.pack_version(calver), semver)
        with self.assertRaises(ValueError):
            updates.pack_version("2026.2.29.0")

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


class UpdateFeed(unittest.TestCase):
    def test_platform_packages(self):
        for platform, (channel, installer) in updates.TARGETS.items():
            with self.subTest(platform=platform), tempfile.TemporaryDirectory() as tmp:
                folder = Path(tmp)
                suffix = "" if channel == "win" else "-" + channel
                package_id = "ThickMarks.Free" if platform == "win32" else "ThickMarks"
                name = f"{package_id}-2026.1229.0{suffix}-full.nupkg"
                package = folder / name
                package.write_bytes(b"demo")
                (folder / installer).write_bytes(b"setup")
                full = dict(PackageId=package_id, Type="Full", Version="2026.1229.0",
                            FileName=name, Size=4, SHA256=hashlib.sha256(b"demo").hexdigest())
                feed = folder / f"releases.{channel}.json"
                feed.write_text(json.dumps(dict(Assets=[full])))
                self.assertEqual(updates.validate(folder, "2026.1229.0", platform),
                                 (feed, package, folder / installer))
                with self.assertRaises(ValueError):
                    updates.validate(folder, "2026.1229.1", platform)
                package.write_bytes(b"diff")
                with self.assertRaisesRegex(ValueError, "checksum"):
                    updates.validate(folder, "2026.1229.0", platform)


class QtSources(unittest.TestCase):
    def test_reuse_only_downloads_notices(self):
        contents = b"verified notices"
        with tempfile.TemporaryDirectory() as temp, \
                patch.object(qt, "NOTICES_SHA256", hashlib.sha256(contents).hexdigest()), \
                patch.object(qt, "urlopen", return_value=io.BytesIO(contents)) as download:
            directory = Path(temp)
            qt.metadata(directory, reuse=True)
            download.assert_called_once_with(qt.BACKUP + "QtNotices.txt", timeout=120)
            self.assertEqual({p.name for p in directory.iterdir()}, {"QtNotices.txt", qt.MANIFEST})
            manifest = (directory / qt.MANIFEST).read_text()
            for name, digest in qt.archives().items():
                self.assertIn(qt.BASE + name, manifest)
                self.assertIn(qt.BACKUP + name, manifest)
                self.assertIn(f"{digest}  {name}\n", manifest)

    def test_tampered_notices_are_rejected(self):
        with tempfile.TemporaryDirectory() as temp, \
                patch.object(qt, "urlopen", return_value=io.BytesIO(b"wrong")):
            with self.assertRaisesRegex(ValueError, "QtNotices.txt"):
                qt.metadata(Path(temp), reuse=True)
            self.assertFalse((Path(temp) / "QtNotices.txt").exists())

    def test_first_release_stages_one_copy(self):
        with patch.dict(os.environ, GITHUB_REPOSITORY=qt.REPOSITORY), patch.object(qt, "obtain") as fetch:
            self.assertTrue(qt.prepare_backup(Path("backup"), qt.BACKUP_TAG[1:]))
            self.assertEqual(fetch.call_count, len(qt.archives()))
            for name, digest in qt.archives().items():
                fetch.assert_any_call(Path("backup") / name, digest)

    def test_later_releases_require_intact_public_backup(self):
        assets = [{"name": name, "digest": f"sha256:{digest}"} for name, digest in qt.archives().items()]
        with patch.object(qt.subprocess, "check_output") as query, patch.object(qt, "obtain") as fetch:
            query.return_value = json.dumps(dict(isDraft=False, assets=assets))
            self.assertFalse(qt.prepare_backup(Path("backup"), "later"))
            for draft, files in [(True, assets), (False, assets[1:]),
                                 (False, [dict(assets[0], digest="wrong"), *assets[1:]])]:
                query.return_value = json.dumps(dict(isDraft=draft, assets=files))
                with self.assertRaisesRegex(ValueError, "backup"):
                    qt.prepare_backup(Path("backup"), "later")
            fetch.assert_not_called()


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
