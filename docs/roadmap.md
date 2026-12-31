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

The [workbench pullout](pullout.md) brings local FreeCAD linking and preview into
the free desktop scope. A saved inspection carries bindings and section defaults.
The optional Python process handles recompute and solid sectioning. Qt Quick
draws the resulting wires and mesh locally. No GLB or Three.js dependency.
Each named project can remember its local FreeCAD model and last synchronized
measurements in a disposable sidecar. The inspector uses one entry in its links
array. Tests cover reopening, the bundled pullout and a sheet built from scratch. Further work
includes other FreeCAD versions and larger models. Keep C++ portable.
No mobile or browser deployment, service sync, WebRTC, pairing, cloud, Todoist
or other Pro integrations. No accounts, telemetry, payments,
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
