# Scope and verification

Implemented in sequence after repository inspection (phase 0).

| Phase | Shipped locally | Verification |
|---|---|---|
| 1 | Project archive, UTF-8 legacy support and separate saves | project.cpp and UI file safety tests |
| 2 | DataFrame composition, ragged row widths and dialects | positional CSV and TSV tests |
| 3 | Load operands, incremental cross-sheet evaluation and structural edits | book.cpp branch, cycle and long-chain tests |
| 4 | Function registry, aggregate ranges and lazy branches | [reference comparison](expression-compatibility.md) |
| 5 | Qt grid, formula bar, tab and scratchpad integration | tableWorkflow and standaloneFiles |
| 6 | Named mapped views | views.cpp mapping and shared edits |
| 7 | Cut counts and reviewed measurements | four-cut regression and sorted workshop test |
| 8 | Checkbox and counter tasks | checklist test |
| 9 | [Workbench](workbench.md), screenshots and [measurements](verification.md) | projectJourney and benchmarks |

Further work includes native platform checks and incremental rendering of very
large mapped views. See verification for limitations. No service work is in progress.

Later, a free local adapter can map persistent sheet identities to FreeCAD
spreadsheets, export values and negotiate manual or automatic two-way updates
with revision and conflict checks. FreeCAD would generate GLB for a separate
Three.js preview. Keep C++ portable for future WebAssembly and mobile builds.
No CAD file operations, previews, WebViews, deployment, sync, WebRTC, pairing,
cloud, Todoist or other Pro integrations here. No accounts, telemetry, payments,
gates, optimization, nesting, XLSX, macros, scripting, pivots or charts.

The separate [Windows sketch prototype](sketch.md) opts into one locally
bundled editor in Qt WebEngine. This exception is limited to sketch documents.
The ordinary desktop release and core have no browser runtime dependency.

## Baseline

Windows x64 i5-12400, VS 18 MSVC 14.51, Ninja Release, Qt 6.8.3 software/offscreen.
At 4b0b2ce use cmake --preset release -DTHICKMARKS_BENCHMARKS=ON,
cmake --build --preset release, ctest --preset release. Both tests passed (5.29 s).
build/release/thickmarks_benchmarks.exe reported 5.27 µs spacing, 4.92 µs energy
(25k each) and 1.999 ms editing first of 1000 lines (100, ten warmups each).
PowerShell Measure-Command around & .\build\release\app\ThickMarks.exe --smoke-test | Out-Null
gave 1140 ms first then 207, 215, 220, 221, 239 ms (median 220 warm).
This includes process teardown and the first correct rendered result.
