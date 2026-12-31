"""Called in an isolated staging directory by ThickMarks. Never opens the original."""
import json
import math
from pathlib import Path
import sys


def differences(local, remote, base):
    result = {}
    for key, n in local.items():
        if key not in remote:
            raise ValueError("Missing alias Spreadsheet." + key)
        close = lambda a, b: math.isclose(a, b, rel_tol=1e-10, abs_tol=1e-7)
        if not close(n, remote[key]):
            changed = key not in base or not close(base[key], remote[key])
            both = changed and key in base and not close(base[key], n)
            result[key] = "both changed" if both else "CAD or new link" if changed else "sheet changed"
    return result


def recompute(doc):
    doc.recompute()
    for obj in doc.Objects:
        if "Invalid" in obj.State or "Error" in obj.State or "Touched" in obj.State:
            raise ValueError(obj.Name + " failed to recompute: " + obj.getStatusString())


def read(sheet, fields, unit):
    result = {}
    for key in fields:
        address = sheet.getCellFromAlias(key)
        if not address:
            raise ValueError("Missing alias Spreadsheet." + key)
        value = sheet.get(address)
        if getattr(value, "Unit", None) != unit or not math.isfinite(value.Value):
            raise ValueError(key + " requires a length in the FreeCAD spreadsheet")
        result[key] = value.Value
    return result


def export(doc, names, fraction, app):
    shapes = {}
    bounds = app.BoundBox()
    for name in names:
        obj = doc.getObject(name)
        s = getattr(obj, "Shape", None)
        if s is None or s.isNull() or not s.isValid() or not s.Solids or s.Volume <= 0:
            raise ValueError(name + " is missing or has invalid solid geometry")
        shapes[name] = s
        bounds.add(s.BoundBox)
    x = bounds.XMin + bounds.XLength * fraction
    y = bounds.YMin + bounds.YLength * fraction
    result = {}
    for name, shape in shapes.items():
        b = shape.BoundBox
        def section(axis, offset):
            return [[list(p) for p in wire.discretize(Deflection=0.01)]
                    for wire in shape.slice(axis, offset) if wire.isClosed()]
        vertices, triangles = shape.tessellate(0.05)
        result[name] = dict(bounds=[b.XMin, b.YMin, b.ZMin, b.XMax, b.YMax, b.ZMax],
                            width=section(app.Vector(0, 1, 0), y),
                            depth=section(app.Vector(1, 0, 0), x),
                            vertices=[list(p) for p in vertices], triangles=triangles)
    return result


def run(req, folder):
    import FreeCAD as app
    import Part
    import Spreadsheet
    create = req["action"] == "create"
    doc = app.newDocument() if create else app.openDocument(str(folder / "source.FCStd"))
    try:
        uid = str(doc.Uid)
        previous = req.get("documentId")
        if previous and previous != uid and not req.get("relink"):
            raise ValueError("Different FreeCAD document at this path. Use Link to choose the model.")
        fields = req["values"]
        if create:
            sheet = doc.addObject("Spreadsheet::Sheet", "Spreadsheet")
            for i, (key, value) in enumerate(fields.items(), 1):
                sheet.set("A%d" % i, key)
                sheet.set("B%d" % i, "%.15g mm" % value)
                sheet.setAlias("B%d" % i, key)
            recompute(doc)
            import pullout
            pullout.build(doc, req.get("model") == "quarter")
        else:
            sheet = doc.getObject("Spreadsheet")
            if sheet is None:
                raise ValueError("Missing Spreadsheet object")
        recompute(doc)
        remote = read(sheet, fields, app.Units.Length)
        diff = differences(fields, remote, {} if previous and previous != uid else req.get("base", {}))
        push = req["action"] in ("push", "force")
        conflict = any(reason != "sheet changed" for reason in diff.values())
        if push and conflict and req["action"] != "force":
            return dict(documentId=uid, conflict=True, remote=remote, diff=diff)
        if push:
            for key in diff:
                sheet.set(sheet.getCellFromAlias(key), "%.15g mm" % fields[key])
            recompute(doc)
            remote = read(sheet, fields, app.Units.Length)
            diff = differences(fields, remote, {})
        if (push or create) and diff:
            raise ValueError("CAD did not retain " + ", ".join(diff))
        shapes = export(doc, req["objects"], req["fraction"], app)
        if create or push:
            doc.saveAs(str(folder / "result.FCStd"))
        return dict(documentId=uid, remote=remote, diff=diff, shapes=shapes)
    finally:
        app.closeDocument(doc.Name)


if __name__ == "__main__":
    folder = Path(__file__).resolve().parent
    sys.path.insert(0, str(folder))
    try:
        result = run(json.loads((folder / "request.json").read_text("utf8")), folder)
        payload = json.dumps(result, allow_nan=False)
    except Exception as exc:
        payload = json.dumps({"error": str(exc) or type(exc).__name__})
    (folder / "reply.json").write_text(payload, encoding="utf8")
