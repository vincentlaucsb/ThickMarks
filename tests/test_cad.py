"""Run with ordinary Python for contracts or FreeCAD Python for the FCStd tests."""
import importlib.util
from pathlib import Path
import shutil
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "cad"))
import adapter


class Contract(unittest.TestCase):
    def test_updates(self):
        key = "Input"
        self.assertEqual(adapter.differences({key: 1}, {key: 2}, {key: 3})[key], "both changed")
        self.assertEqual(adapter.differences({key: 1}, {key: 2}, {key: 2})[key], "sheet changed")
        self.assertEqual(adapter.differences({key: 1}, {key: 1}, {}), {})
        with self.assertRaisesRegex(ValueError, key):
            adapter.differences({key: 1}, {}, {})

    def test_bad_recompute(self):
        class Object:
            State = ["Invalid"]
            Name = "Tool"
            def getStatusString(self):
                return "bad geometry"

        class Doc:
            Objects = [Object()]
            def recompute(self):
                pass

        with self.assertRaisesRegex(ValueError, "Tool failed"):
            adapter.recompute(Doc())


@unittest.skipUnless(importlib.util.find_spec("FreeCAD"), "Requires FreeCAD")
class Integration(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.folder = Path(self.tmp.name)
        self.source = self.folder / "source.FCStd"
        inches = dict(OutsideWidth=21.375, OutsideDepth=20, WallHeight=3, LeftWall=.75,
                      RightWall=.75, FrontWall=.75, BackWall=.75, ClearWidth=19.875,
                      LeftRecess=.25, RightRecess=.25, FrontRecess=.25, BackRecess=.25,
                      PanelWidth=20.375, PanelDepth=19, PanelStock=.5, GrooveOffset=.25,
                      GrooveWidth=.5)
        self.values = {k: n*25.4 for k, n in inches.items()}
        self.request = dict(values=self.values, fraction=.5,
                            objects=["Left", "Right", "Front", "Back", "Bottom"])
        self.initial = self.run_job("create")
        self.request["base"] = self.initial["remote"]
        shutil.copy(self.folder / "result.FCStd", self.source)

    def run_job(self, action):
        return adapter.run(dict(self.request, action=action), self.folder)

    def test_geometry(self):
        baseline = self.initial["shapes"]
        self.assertEqual(len(baseline["Left"]["depth"]), 0)
        self.assertEqual(len(baseline["Front"]["width"]), 0)
        self.assertAlmostEqual(baseline["Bottom"]["bounds"][0], 12.7)
        self.assertAlmostEqual(baseline["Bottom"]["bounds"][4], 495.3)
        for width, left, right in [(19.375, 1, 20.375), (20.3125, .53125, 20.84375),
                                   (20.375, .5, 20.875)]:
            self.values["PanelWidth"] = width*25.4
            shapes = self.run_job("push")["shapes"]
            for wall in ["Left", "Right", "Front", "Back"]:
                self.assertEqual(shapes[wall]["bounds"], baseline[wall]["bounds"])
            panel = shapes["Bottom"]["bounds"]
            self.assertAlmostEqual(panel[0], left*25.4)
            self.assertAlmostEqual(panel[3], right*25.4)
        self.values.update(LeftRecess=3.175, PanelWidth=514.35, FrontRecess=0,
                           BackRecess=0, PanelDepth=469.9)
        shapes = self.run_job("push")["shapes"]
        self.assertAlmostEqual(shapes["Bottom"]["bounds"][0], 15.875)
        self.assertAlmostEqual(shapes["Bottom"]["bounds"][1], 19.05)
        for _, y, _ in shapes["Front"]["depth"][0]:
            self.assertAlmostEqual(min(abs(y), abs(19.05-y)), 0)

    def test_quarter_corners(self):
        import FreeCAD as app
        # Independent cross-section above the grooves. At z=2 in the ring must
        # occupy the complete 1/2 in perimeter with four 1/4 square tongues.
        self.request["model"] = "quarter"
        self.values.update({k: 12.7 for k in ("LeftWall", "RightWall", "FrontWall", "BackWall")})
        self.values.update(Joint=6.35, ClearWidth=517.525, EndLength=530.225,
                           GrooveWidth=6.35, PanelStock=6.35, PanelWidth=530.225, PanelDepth=495.3)
        self.run_job("create")
        doc = app.openDocument(str(self.folder / "result.FCStd"))
        try:
            for x in (.125, .375, .625, 20.75, 21, 21.25):
                for y in (.125, .375, .625, 19.375, 19.625, 19.875):
                    p = app.Vector(x*25.4, y*25.4, 50.8)
                    actual = [n for n in ("Left", "Right", "Front", "Back")
                              if doc.getObject(n).Shape.isInside(p, 1e-6, True)]
                    dx, dy = min(x, 21.375-x), min(y, 20-y)
                    if dx < .25 or (dx < .5 and not .25 < dy < .5):
                        expected = ["Left" if x < 1 else "Right"]
                    elif dy < .5:
                        expected = ["Front" if y < 1 else "Back"]
                    else:
                        expected = []
                    self.assertEqual(actual, expected, (x, y))
        finally:
            app.closeDocument(doc.Name)

    def test_unit_failure(self):
        import FreeCAD as app
        doc = app.openDocument(str(self.source))
        sheet = doc.Spreadsheet
        try:
            sheet.set(sheet.getCellFromAlias("GrooveWidth"), "5 kg")
            doc.recompute()
            with self.assertRaisesRegex(ValueError, "GrooveWidth requires a length"):
                adapter.read(sheet, ["GrooveWidth"], app.Units.Length)
        finally:
            app.closeDocument(doc.Name)

    def test_roundtrip(self):
        self.values["GrooveWidth"] = 14
        self.run_job("push")
        shutil.copy(self.folder / "result.FCStd", self.source)
        self.assertAlmostEqual(self.run_job("refresh")["remote"]["GrooveWidth"], 14)
        before = self.source.read_bytes()
        self.values.update(GrooveWidth=17, PanelWidth=492.125)
        diff = self.run_job("push")["diff"]
        self.assertEqual(diff["GrooveWidth"], "both changed")
        self.assertEqual(diff["PanelWidth"], "sheet changed")
        self.assertEqual(self.source.read_bytes(), before)
        self.assertEqual(self.run_job("force")["remote"]["GrooveWidth"], 17)

    def test_replaced_model(self):
        self.request["documentId"] = "previous-model"
        with self.assertRaisesRegex(ValueError, "Different FreeCAD document"):
            self.run_job("push")
        self.request["relink"] = True
        self.values["GrooveWidth"] = 13
        self.assertEqual(self.run_job("refresh")["diff"]["GrooveWidth"], "CAD or new link")

    def test_errors(self):
        before = self.source.read_bytes()
        self.values["Missing"] = 1
        with self.assertRaisesRegex(ValueError, "Missing"):
            self.run_job("refresh")
        del self.values["Missing"]
        self.values["PanelWidth"] = -1
        with self.assertRaisesRegex(ValueError, "Bottom"):
            self.run_job("push")
        self.assertEqual(self.source.read_bytes(), before)


if __name__ == "__main__":
    unittest.main()
