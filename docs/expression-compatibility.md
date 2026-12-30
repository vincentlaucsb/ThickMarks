# Expression compatibility

Independent implementation. Reviewed [Expressions](https://github.com/FreeCAD/FreeCAD-documentation/blob/main/wiki/Expressions.md),
[Expression.cpp](https://github.com/FreeCAD/FreeCAD/blob/930dd9a76203a3260b1e6256c70c1c3cad8c5cb8/src/App/Expression.cpp)
and [Spreadsheet/App](https://github.com/FreeCAD/FreeCAD/tree/930dd9a76203a3260b1e6256c70c1c3cad8c5cb8/src/Mod/Spreadsheet/App).
Run scripts/check_freecad.py with FreeCAD's bundled Python for reference values.
It creates only a transient object. On Windows 0.20.2 revision 29603, all lowercase
probes except cbrt matched the expected values. Uppercase SUM and cbrt were unknown.
See tests/book.cpp and tests/math.cpp for the independent engine checks.

| Status | Functions | Semantics |
|---|---|---|
| Reference examples checked | abs sqrt ceil floor round trunc mod pow | ties away from zero, truncation toward zero, dividend sign for mod |
| Reference examples checked | hypot cath | two or three nonnegative quantities, hypotenuse first for cath |
| Reference examples checked | sin cos tan asin acos atan atan2 | degrees, inverse returns deg, atan2(y,x) accepts matching dimensions |
| Reference examples checked | sinh cosh tanh exp log log10 | scalar input, natural log and base 10 |
| Reference examples checked | sum average min max count stddev | sample standard deviation (n−1), at least two observations |
| Native | cbrt IF IFERROR AND OR NOT MEDIAN COUNTA ROUND_TO ROUND_UP_TO ROUND_DOWN_TO | positive compatible increments, lazy conditional and error fallback |
| Spreadsheet only | COUNTER COUNTER_TOTAL COUNTER_REMAINING | [COUNTER](spreadsheet.md#counters) wraps the whole goal expression. Both helpers take a single counter cell reference. |
| Differences | Case-insensitive functions, avg alias, comma or semicolon, decimal point | No decimal comma, radian suffix or general CAD object syntax |

Use compatible dimensions for arithmetic comparisons. Conditions use scalar zero
as false. Both IF and ?: skip the inactive expression at runtime. Parsing and cycle
checks include both branches. Both branches must compile. Logical functions are eager.
Direct range arguments ignore text, booleans and blanks except COUNTA counts nonempty
values. Errors propagate. COUNT accepts mixed dimensions, numeric reductions require
compatible dimensions. Empty SUM and counts are zero. Other empty reductions fail.
Power accepts integer exponents within ±1024. Rounding acts in the preferred display
unit. Transcendentals use Boost decimal approximations. General parity on domains,
precision, angle syntax, units, ranges and error messages is unverified.
COUNTIF, SUMIF, XLOOKUP, INDEX, MATCH, CONCAT, TRIM, LEFT, RIGHT, BOARD_FEET,
CUT_COUNT and EQUAL_SPACING are unsupported.
