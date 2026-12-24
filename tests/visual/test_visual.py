"""Synthetic fixtures plus an opt-in, isolated drill using three real capture runs."""
from contextlib import redirect_stdout
from io import StringIO
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from PIL import Image, PngImagePlugin

from compare import SCENARIOS, compare
import visual


def pattern(path, size=(4, 2), changed=False):
    image = Image.new("RGB", size, "white")
    image.putpixel((0, 0), (0, 0, 0))
    if changed:
        image.putpixel((2, 1), (255, 254, 255))
    image.save(path)


def snapshot(folder):
    return {file.name: file.read_bytes() for file in folder.iterdir()}


class Tests(unittest.TestCase):
    def setUp(self):
        self.enterContext(redirect_stdout(StringIO()))
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name).resolve()
        self.actual = self.root / "actual"
        self.refs = self.root / "expected"
        self.report = self.root / "report"
        self.revision = "1" * 40
        self.enterContext(patch.dict(SCENARIOS, {"pad": (4, 2), "popup": (4, 2)}, clear=True))
        self.enterContext(patch.object(visual, "BASELINES", self.refs))
        for directory in [self.actual, self.refs]:
            directory.mkdir()
            for name in SCENARIOS:
                pattern(directory / f"{name}.png")

    def check(self):
        before = snapshot(self.refs)
        summary = compare(self.actual, self.refs, self.report, {"data": "<script>"}, [])
        self.assertEqual(before, snapshot(self.refs))
        self.assertNotIn("<script>", (self.report / "index.html").read_text(encoding="utf-8"))
        return summary

    def test_metadata_and_formats(self):
        info = PngImagePlugin.PngInfo()
        info.add_text("comment", "Ignore this")
        pad = self.actual / "pad.png"
        with Image.open(pad) as image:
            rgba = image.convert("RGBA")
        rgba.save(pad, pnginfo=info)
        self.assertFalse(self.check()["failures"])

    def test_one_changed_channel(self):
        pattern(self.actual / "popup.png", changed=True)
        row = self.check()["scenarios"][0]
        self.assertEqual((row["name"], row["changed"], row["percent"]), ("popup", 1, 12.5))
        self.assertEqual(row["bounds"], (2, 1, 3, 2))
        self.assertTrue((self.report / row["diff"]).is_file())

    def test_size_and_blank(self):
        pattern(self.actual / "pad.png", (5, 3))
        Image.new("RGB", (4, 2)).save(self.actual / "popup.png")
        result = self.check()
        self.assertEqual(result["failures"], ["pad", "popup"])
        row = result["scenarios"][0]
        self.assertEqual((row["expected_size"], row["actual_size"]), ((4, 2), (5, 3)))
        self.assertNotIn("diff", row)

    def test_missing_and_corrupt(self):
        (self.actual / "pad.png").unlink()
        (self.refs / "pad.png").write_bytes(b"")
        (self.actual / "popup.png").write_bytes(b"corrupt")
        (self.refs / "popup.png").unlink()
        result = self.check()
        self.assertEqual(result["failures"], ["pad", "popup"])
        self.assertTrue(all(len(row["errors"]) == 2 for row in result["scenarios"]))

    def test_reject_damaged_png_end(self):
        path = self.actual / "pad.png"
        path.write_bytes(path.read_bytes()[:-4])
        row = self.check()["scenarios"][0]
        self.assertIn("PNG end marker", row["errors"][0])
        self.assertIn("expected", row)

    def test_diff_error_preserves_both_images(self):
        with patch("compare.pixels", side_effect=OSError("diff write failure")):
            summary = self.check()
        self.assertEqual(summary["failures"], ["pad", "popup"])
        page = (self.report / "index.html").read_text(encoding="utf-8")
        self.assertIn("diff write failure", page)
        for row in summary["scenarios"]:
            for key in ("actual", "expected"):
                self.assertIn(f'href="{row[key]}"', page)

    def test_bad_scenarios_and_overlap(self):
        with self.assertRaises(ValueError):
            compare(self.actual, self.refs, self.refs / "out", {}, [])
        for invalid in ({}, {"../outside": (4, 2)}, {"pad": (0, 2)}):
            with patch.dict(SCENARIOS, invalid, clear=True), self.assertRaises(ValueError):
                self.check()

    def test_failed_ctest_does_not_compare_stale_files(self):
        (self.root / "VERSION").write_text("2026.12.24.0")
        with (patch.object(visual, "ROOT", self.root),
              patch.object(visual, "runtime", return_value=visual.CANONICAL),
              patch.dict(os.environ, {}, clear=True),
              patch.object(subprocess, "check_output", return_value=self.revision),
              patch.object(subprocess, "run", return_value=subprocess.CompletedProcess([], 8, "fail"))):
            old = visual.new_run()
            shutil.copytree(self.actual, old, dirs_exist_ok=True)
            self.assertEqual(visual.run_tests("verify"), 8)
            summary, = old.parent.glob("*/report/summary.json")
            self.assertEqual(json.loads(summary.read_bytes())["failures"], ["pad", "popup"])
            self.assertFalse((summary.parent / "candidates.json").exists())

    def test_local_approval_only(self):
        metadata = dict(runtime=visual.CANONICAL, revision=self.revision, run="test")
        pattern(self.actual / "pad.png", changed=True)
        summary = compare(self.actual, None, self.report, metadata, [])
        visual.candidates(summary, self.report)
        args = (self.report, "pad", self.revision)
        before = snapshot(self.refs)
        with patch.dict(os.environ, {"CI": "true"}), self.assertRaises(ValueError):
            visual.approve(*args)
        with patch.dict(os.environ, {}, clear=True):
            for name, revision in [("../pad", self.revision), ("pad", "2" * 40)]:
                with self.assertRaises(ValueError):
                    visual.approve(self.report, name, revision)
            self.assertEqual(before, snapshot(self.refs))
            visual.approve(*args)
            self.assertEqual(snapshot(self.refs)["popup.png"], before["popup.png"])
            self.assertNotEqual(snapshot(self.refs)["pad.png"], before["pad.png"])
            (self.report / "actual-pad.png").write_bytes(b"tampered")
            with self.assertRaises(ValueError):
                visual.approve(*args)
            (self.report / "candidates.json").write_text("{}")
            with self.assertRaises(ValueError):
                visual.approve(*args)


def drill(runs):
    # These copies are never installed. Leave the example report in its own build folder.
    run = visual.new_run()
    report = run / "report"
    with tempfile.TemporaryDirectory() as temp:
        refs = Path(temp).resolve()
        for name in SCENARIOS:
            shutil.copyfile(runs[0] / f"{name}.png", refs / f"{name}.png")
        before = snapshot(refs)
        for index, actual in enumerate(runs):
            result = compare(actual, refs, run / f"check-{index}", {"run": index}, [])
            if result["failures"]:
                sys.exit(f"Rendering drift in {actual} — see {run}")
        with Image.open(refs / "desktop.png") as image:
            image.paste("red", (24, 24, 44, 34))
            image.save(run / "desktop.png")
        for name in SCENARIOS.keys() - {"desktop"}:
            shutil.copyfile(refs / f"{name}.png", run / f"{name}.png")
        result = compare(run, refs, report, {"demo": "Changed region in a temporary copy"}, [])
        if result["failures"] != ["desktop"] or snapshot(refs) != before:
            sys.exit("Verification missed a deliberate change or modified a reference")
        print(f"All three runs matched. Deliberate change detected. See {report / 'index.html'}")


if __name__ == "__main__":
    if sys.argv[1:2] == ["--drill"]:
        if len(sys.argv) != 5:
            sys.exit("Supply exactly three capture run directories")
        drill([Path(path) for path in sys.argv[2:]])
    else:
        unittest.main()
