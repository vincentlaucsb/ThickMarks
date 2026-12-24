"""Optional in-memory FreeCAD expression comparison. No CAD files are accessed."""
import FreeCAD as app
import math

print(app.Version())
doc = app.newDocument()
probe = doc.addObject("App::FeaturePython", "Probe")
cases = {
    "hypot(3;4)": 5, "hypot(2;3;6)": 7, "cath(5;3)": 4, "cath(7;2;3)": 6,
    "sin(30)": .5, "asin(0.5)": 30, "atan2(1;0)": 90, "atan2(3 mm;4 mm)": 36.8698976458,
    "sum(1;2;3)": 6, "SUM(1;2;3)": 6, "stddev(1;2;3)": 1,
    "round(-2.5)": -3, "trunc(-2.7)": -2, "mod(-5;2)": -1, "pow(2;3)": 8,
    "cbrt(8)": 2, "cos(60)": .5, "tan(45)": 1, "acos(0)": 90, "atan(1)": 45,
    "sinh(0)": 0, "cosh(0)": 1, "tanh(0)": 0, "exp(0)": 1, "log(1)": 0, "log10(100)": 2,
    "min(2;3)": 2, "max(2;3)": 3, "average(1;2;3)": 2, "count(1;2;3)": 3,
    "sqrt(4)": 2, "abs(-1)": 1, "ceil(-2.1)": -2, "floor(-2.1)": -3,
}
for source, expected in cases.items():
    try:
        result = probe.evalExpression(source)
        value = getattr(result, "Value", result)
        print(source, result, "match" if math.isclose(value, expected, abs_tol=1e-10) else "differs")
    except Exception as exc:
        print(source, str(exc).splitlines()[0])
app.closeDocument(doc.Name)
