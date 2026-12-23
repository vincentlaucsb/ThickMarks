# ThickMarks

**Finally, a mark you can see.**

ThickMarks is an offline desktop calculator for workshop measurements and dimensional math. Type expressions on separate lines, name values, and inspect any result. A yellow tape shows where to find the mark and how much rounding changes it.

![ThickMarks showing a kitchen cart layout and shelf spacing in Windows Qt Quick](docs/desktop.png)

[Dark theme](docs/dark.png) · [Keyboard shortcuts](docs/shortcuts.md) · [Releases](docs/releases.md) · [Language and engine guide](docs/engine.md) · [Building and deployment](docs/build.md)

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

## Working with a scratchpad

- Each line is independent except for variables defined above it. Edit any earlier line to recalculate the following lines. Use # for headings and inline comments.
- Click a result to inspect it. Double-click a result to copy it. Conversion controls change the display. Use `to` in the expression to save a preferred unit.
- Select a tape increment from 1/2 through 1/64 inch. Nearest ties round away from zero. Down means floor and Up means ceiling. The red marker identifies the chosen tick. The diamond shows the calculated position when it differs.
- The menu next to Open contains recent documents and Save As. UTF-8 `.thickmarks` files contain source text only. Unsaved text is backed up separately after a short pause. Export Markdown writes a separate table with original results, the active conversion and labelled tape readings.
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

Download the archive for your platform from [GitHub Releases](https://github.com/vincentlaucsb/ThickMarks/releases) when available. Extract the full archive. See the [release guide](docs/releases.md) for versioning, verification and platform requirements.

## Build and run

Use a C++23 compiler, CMake 3.25+, Ninja, a bootstrapped vcpkg checkout, and shared Qt 6.8+ with Quick Controls and SVG. Set VCPKG_ROOT and CMAKE_PREFIX_PATH to the vcpkg and Qt kit directories. Put the kit's bin directory on PATH, especially on Windows.

```sh
cmake --preset release
cmake --build --preset release
ctest --preset release
```

Launch `build/release/app/ThickMarks.exe` on Windows, `build/release/app/ThickMarks` on Linux, or `open build/release/app/ThickMarks.app` on macOS. Substitute the `core` preset in all three commands for a Qt-free build and tests. See [build instructions](docs/build.md) for environment setup, packaging, sanitizers and benchmarks.

On Windows, set `THICKMARKS_DEV=1` to have local Release builds [maintain a per-user installation](docs/build.md#keep-a-local-windows-installation-up-to-date) with a Start menu shortcut.

## Phase 1 limits

The editor uses one unwrapped expression per line. Variable names cannot shadow units. The engine accepts integer exponents, registered conversion targets and multiplicative units. It has no exchange rates, affine temperatures or symbolic simplification. Irrational results are approximate. Recovery is single-writer and a crash can lose the last few keystrokes. Desktop document limits are 4 MiB and 10,000 lines. See [numeric and parsing limits](docs/engine.md).

## License

Original code is [MIT licensed](LICENSE). The desktop app uses dynamically linked Qt under LGPLv3. See [dependencies and notices](docs/THIRD_PARTY.md).
