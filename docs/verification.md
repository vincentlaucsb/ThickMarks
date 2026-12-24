# Workbench verification

Windows 11 x64, Core i5-12400, MSVC 19.51, CMake 4.3.2, Ninja, Release,
Qt 6.8.3 Basic, offscreen software rendering. Measurements are local elapsed
times. They include allocator and system-load variation.

## Reproduce

From a developer shell with [build dependencies](build.md), run

```powershell
cmake --preset release -DTHICKMARKS_BENCHMARKS=ON
cmake --build --preset release -j 5
ctest --preset release
cmake --preset core
cmake --build --preset core -j 5
ctest --preset core
cmake --preset sanitize
cmake --build --preset sanitize -j 5
ctest --preset sanitize
$env:QT_QPA_PLATFORM="offscreen"
$env:QT_QUICK_BACKEND="software"
$env:THICKMARKS_SHOT="$pwd/build/phase9.png"
build/release/app/thickmarks_ui_tests.exe -o build/journey.txt,txt
1..6 | ForEach-Object { (Measure-Command { & .\build\release\app\ThickMarks.exe --smoke-test | Out-Null }).TotalMilliseconds }
build/release/thickmarks_benchmarks.exe
build/release/thickmarks_sheet_benchmarks.exe
python -m unittest discover -s scripts -p 'test_*.py'
```

- Release core and desktop passed. Catch2 reported 44 cases and 218,097 assertions.
  Qt reported 14 passes including setup and cleanup. Qt-free core passed independently.
  The MSVC AddressSanitizer core run passed (27.27 seconds). All eight Python
  release tests passed. Formatting passed with clang-format 19.1.7.
- GCC 16.2 MinGW optional preset passed core and the C++26 reflection CSV executable.
  See [quality](quality.md). The sibling parser was at 9178c386 for this check.
  MinGW CMake could not verify the download certificate, so the configure command
  used `-DFETCHCONTENT_SOURCE_DIR_MINIZ=$pwd/build/release/_deps/miniz-src`
  to reuse the Release hash-verified sources. The normal build uses the public pin.
- The [FreeCAD probe](expression-compatibility.md) used the Python bundled with
  FreeCAD 0.20.2. It is independent of the app and test executables.
- Workbench exercised opening, parameter changes, four real Quick button clicks,
  dimension review, undo, save and reopen. The standalone workflow also covers
  legacy overwrite protection, Unicode .thickscratch, in-place TSV, inert CSV,
  project conversion and locked recovery. [Captures and instructions](workbench.md)
  use installed system fonts copied into a local QT_QPA_FONTDIR for rendering.
- The staged Windows app passed --smoke-test with the Qt kit's platforms folder
  supplied via QT_QPA_PLATFORM_PLUGIN_PATH. The Windows deployment includes
  qwindows, so the offscreen plugin had to come from the kit. A hidden native
  window did not confirm a rendered frame. Native interaction, hardware touch,
  Linux, macOS and release signing remain unverified.

## Timing results

[Initial baseline](roadmap.md) was measured before changing the tree. Warm startup
through the first correct result and shutdown went from 220 to 211 ms median
(five trials excluding one initial launch, final 211, 238, 218, 197, 192 ms).
Do not interpret the first launch as a controlled cold-cache measurement.

The first three final runs measured 2.274 ms median for editing the first of
1,000 lines versus 1.999 ms initially. To investigate, build the original
4b0b2ce tree separately with the same compiler and Release flags, app and tests
off, benchmarks on. Run its benchmark then the new one, alternating five times.
Medians below show no consistent large slowdown. The 1,000-line ranges overlap
at 1.808–1.963 ms originally and 1.788–1.950 ms now.

| Benchmark | Original rebuild | New | Iterations per run |
|---|---:|---:|---:|
| Spacing evaluation | 4.609 µs | 4.674 µs | 25,000 |
| Energy evaluation | 4.024 µs | 4.011 µs | 25,000 |
| Edit first of 1,000 lines | 1.870 ms | 1.865 ms | 100 |

[Sheet benchmark](../benchmarks/sheets.cpp) generates five-column records with
part names, lengths, zero-padded codes, counts and one formula every 100 rows.
Loads include graph construction. Saves serialize to memory. One process,
arithmetic mean over the stated repetitions. No disk sync, GUI layout or paint
is included. There was no previous spreadsheet implementation.

| Rows | Load ×3 | CSV save ×3 | First dependent edit ×1 | Random edit ×1,000 |
|---:|---:|---:|---:|---:|
| 100 | 0.77 ms | 0.040 ms | 0.025 ms | 1.84 µs |
| 10,000 | 27.09 ms | 3.82 ms | 0.096 ms | 1.99 µs |
| 100,000 | 268.76 ms | 34.66 ms | 0.366 ms | 2.22 µs |

Random row selection uses MT19937 seed 42. A 10,000-cell batch took 21.54 ms
once. Two 100,000-row sheets plus one pad compressed in 153.16 ms on average
over three runs. A 10,000-formula chain including its input took 29.16 ms per
edit over three runs. Incrementing the eleventh visible item of a pre-sorted,
filtered 1,000-part list took 6.74 µs over 100 iterations. This last number
measures count validation, edit, graph and history, excluding projection rebuild.
Windows working set rose by 28,672 bytes for 1,000 sparse format overrides and
5,079,040 bytes for 100,000 overrides relative to the same baseline. Allocator
reuse and paging make these observations unsuitable as per-cell memory costs.

## Boundaries

- Unsorted grid value edits use inverse batches and targeted updates. Structural
  operations take full archive undo snapshots. Sorting, filtering and mapped views
  rebuild presentation data synchronously. Large archives and lists can pause the UI.
- CSV saves normalize quoting. Delimiter selection is explicit apart from the
  .csv and .tsv defaults. Clipboard transfers use tab-separated raw fields.
  Cut moves require a single sheet in source order. Width adjustments and current
  sort/filter are session presentation choices. Adding or reordering tabs clears
  grid history. Scratchpad text has its own native undo.
- A formula with invalid syntax stays editable and cannot be rebound until repaired.
  The graph tracks both conditional branches. The [matrix](expression-compatibility.md)
  describes the independent subset. No CAD document operations, external service
  access, synchronization, preview, deployment to browsers or paid features were added.
