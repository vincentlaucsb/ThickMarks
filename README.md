# ThickMarks

**Measure twice. Calculate once.**

ThickMarks is an offline desktop calculator for workshop measurements and dimensional math. Start typing on the scratchpad or keep calculations, spreadsheets, cut lists and checklists together in a local project. A yellow tape shows where to find the mark and how much rounding changes it.

![ThickMarks showing a kitchen cart layout and shelf spacing in Windows Qt Quick](docs/desktop.png)

[Dark theme](docs/dark.png) · [Keyboard shortcuts](docs/shortcuts.md) · [Releases](docs/releases.md) · [Language and engine guide](docs/engine.md) · [Building and deployment](docs/build.md)

[Open the recessed pullout example](examples/WorkbenchPullout.thickmarks) or
[follow the inspection walkthrough](docs/pullout.md). FreeCAD is optional for local model inspection.

## Try it

```text
# Shelf spacing
width = 46"
allowance = 3 1/2"
spacing = (width - allowance) / 3
spacing * 3 + allowance
```

Select the spacing result. Its exact value is 14 1/6". The nearest sixteenth is 14 3/16", or 1/48" above the calculation. Choose Down for 14 1/8". The last expression still evaluates to 46". The tape is a graduation guide and is not life-sized.

| Expression | Result |
|---|---:|
| `5′ 7⅜″ + 14 1/2"` | 6' 9 7/8" |
| `8 ft * 3.5 in * 1.5 in` | 504 in³ |
| `504 in^3 to boardfeet` | 3.5 board ft |
| `1 cup to fluid ounces` | 8 fl oz |
| `$39/5 gallons` | $7.8/gal |
| `2 gal per minute * 1 min 30 s` | 3 gal |
| `1 lb 8 oz to grams` | 680.388555 g |
| `2000 mAh * 3.7 V` | 7.4 Wh |
| `60 miles / 2 hours` | 30 mph |
| `120 V * 8 A * 40 hours` | 38.4 kWh |
| `38.4 kWh to MJ` | 138.24 MJ |
| `38.4 kWh * $0.14/kWh` | $5.376 |
| `sqrt(144 ft²)` | 12 ft |
| `0.1 + 0.2` | 0.3 |

## Work on a project

The optional [Windows Sketch build and two-minute demo](docs/sketch.md) link
handwritten labels to live cell values. The feature is off by default.

Open [Workbench.thickmarks](examples/Workbench.thickmarks) and follow the [workbench walkthrough](docs/workbench.md).
Open a project directly from Explorer or use **Files** for recent files and
project items. **+ Tab** adds a spreadsheet, scratchpad or (in the Sketch build)
sketch. Each new item starts in its own tab. To see a measurement sheet in two
tabs, go to the second tab and choose **Files** then **Add** beside the sheet.
Edits appear in both tabs. Click its name to cycle through them. **Hide here**
removes just that occurrence. **Combine** moves an item that appears in only one tab.
**Separate** puts it back in its own tab. Drag the divider to resize the panes.

[See the Files pane](docs/screens/files.png). A tab holds up to one item of each
kind in a single project. Save to keep the grouping. The **Autosave** checkbox
on a saved project opts in for this session. It starts off each time you open it.

In a sheet, name a cell in the formula bar and refer to it with `=Parameters.CabinetDepth - 2 in`.
Open **Measure** to compare exact inches, decimal inches, metric and the tape mark.
Enter `=COUNTER(6)` or choose **Edit → Turn into counter** on a whole number.
Use **+**, **−** and **↺** in the cell. If A1 shows 2 of 6, `=A1` gives 2,
`=COUNTER_TOTAL(A1)` gives 6 and `=COUNTER_REMAINING(A1)` gives 4.
Use **+ View** to map columns to a cut list or checklist. Tapping **+** changes
the source count. A changed dimension flags completed cuts for review.

Open CSV or TSV to edit the original directly. External formulas start disabled.
For other separators use the menu next to Open. **Save As Project** keeps names,
display settings and progress history in a separate file. See the [file format](docs/project-format.md),
[spreadsheet guide](docs/spreadsheet.md) and [function matrix](docs/expression-compatibility.md).

## Working with a scratchpad

Launch without a file to resume the [Quick scratchpad](docs/screens/quick-pad.png). It saves locally
after a short pause and when you leave it. **Clear** starts fresh and **Undo**
restores the text while the pad stays open. Return from **Files**. **New** starts
a separate untitled pad. Save a named copy when the calculation needs a home.
Recovery of interrupted work takes priority on a normal launch.

- Each line is independent except for variables defined above it. Edit any earlier line to recalculate the following lines. Use # for headings and inline comments.
- Click a result to inspect it. Double-click a result to copy it. Conversion controls change the display. Use `to` in the expression to save a preferred unit.
- Select a tape increment from 1/2 through 1/64 inch. Nearest ties round away from zero. Down means floor and Up means ceiling. The red marker identifies the chosen tick. The diamond shows the calculated position when it differs.
- The menu next to Open contains recent documents and Save As. New standalone pads use `.thickscratch`. Existing text-only `.thickmarks` files stay readable and save as text. Projects use ZIP archives with the same `.thickmarks` extension. Unsaved text is backed up separately after a short pause. Export Markdown writes a separate table with original results, the active conversion and labelled tape readings.
- Choose System, Light or Dark under Settings. Narrow windows place the scrollable inspector below the editor.

| Action | Shortcut |
|---|---|
| Insert variable | Ctrl+Space (Command+Shift+I on macOS) |
| New, Open, Save | Ctrl+N, Ctrl+O, Ctrl+S |
| Save As | Ctrl+Shift+S |
| Export Markdown | Ctrl+Shift+E |
| Copy inspected result | Ctrl+Shift+C |
| Undo, redo | Ctrl+Z, platform redo shortcut |
| Select all, cut, copy, paste | Ctrl+A, Ctrl+X, Ctrl+C, Ctrl+V |

Use Command on macOS for standard shortcuts. Change the seven application bindings under **Settings → Keyboard shortcuts**.

The variable picker lists definitions available above the cursor. Press ↑ or ↓ to select, Enter to insert, or Escape to cancel. When there are more variables than fit comfortably, type in the search field to narrow the list.

![Searching variables in the ThickMarks scratchpad](docs/variables.png)

## Units

| Dimension | Common spellings |
|---|---|
| Length | in, ", ft, ', yd, mi, mm, cm, m, km |
| Area | squared lengths (ft2, ft^2, ft², square feet), acres |
| Volume | cubed lengths, L, dL, cL, mL, cc, boardfeet, bf |
| US liquid volume | gal, qt, pt, cup, fl oz, fl. oz., FLOZ, fluid ounces, tbsp, tsp |
| Flow | gal/min, GPM, L/min, mL/s, fl oz/h, ft³/min, CFM |
| Time | ms, s, min, h, days, weeks |
| Mass | mg, g, kg, oz, lb |
| Electrical and energy | mV, V, kV, mA, A, mAh, Ah, mW, W, kW, MW, mWh, Wh, kWh, MWh, J, kJ, MJ |
| Speed | mph, km/h, m/s |
| Cost | USD, $, costs per unit |

Use `oz` for mass and `fl oz` for US liquid volume. Combine larger and smaller units in descending order, as in `1 cup 2 tbsp` or `1 h 30 min`. Singular and plural names and common electrical aliases such as v and amps are accepted. Case matters. V × A models ideal power. AC real power may also depend on power factor.

## Getting ThickMarks

Download ThickMarks from [GitHub Releases](https://github.com/vincentlaucsb/ThickMarks/releases).
For automatic updates, choose the experimental Windows setup, macOS installer or Linux AppImage.
For manual updates, extract the entire versioned ZIP or tar.gz archive.
See the [release guide](docs/releases.md) for verification and platform requirements.

## Build and run

Use a C++23 compiler, CMake 3.25+, Ninja, a bootstrapped vcpkg checkout, and shared Qt 6.8+ with Quick Controls and SVG. Set VCPKG_ROOT and CMAKE_PREFIX_PATH to the vcpkg and Qt kit directories. Put the kit's bin directory on PATH, especially on Windows.

```sh
cmake --preset release
cmake --build --preset release
ctest --preset release
```

Launch `build/release/app/ThickMarks.exe` on Windows, `build/release/app/ThickMarks` on Linux, or `open build/release/app/ThickMarks.app` on macOS. Substitute the `core` preset in all three commands for a Qt-free build and tests. See [build instructions](docs/build.md) for environment setup, packaging, sanitizers and benchmarks.

On Windows, set `THICKMARKS_DEV=1` to have local Release builds [maintain a per-user installation](docs/build.md#keep-a-local-windows-installation-up-to-date) with a Start menu shortcut.

## Scratchpad limits

The scratchpad uses one unwrapped expression per line. Variable names cannot shadow units. The engine accepts integer exponents, registered conversion targets and multiplicative units. It has no exchange rates, affine temperatures or symbolic simplification. Irrational results are approximate. Recovery is single-writer and a crash can lose the last few keystrokes. Desktop scratchpad limits are 4 MiB and 10,000 lines. See [numeric and parsing limits](docs/engine.md).

## License

Original code is [MIT licensed](LICENSE). The desktop app uses dynamically linked Qt under LGPLv3. See [dependencies and notices](docs/THIRD_PARTY.md).
