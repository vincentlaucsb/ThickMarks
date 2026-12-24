# Windows sketch prototype

A sheet value can sit beside a handwritten label without retyping the measurement
or scaling the drawing. Changing the calculation keeps the annotation current.
Cut counts and their review history remain separate from the plan.

## Working with tabs

**+ Tab** creates a scratchpad, spreadsheet or sketch. Each starts in a separate
tab. A sketch can be drawn and saved without a sheet. **Combine** beside the
tabs moves another item in the project into the current tab. Repeat to show
one of each kind. **Combine** then **Separate** returns an item to its own tab.
For a shared sheet, use **Files** then **Add** beside it from a sketch tab.
Repeat for a second sketch. Both now show the same measurements. **Hide here**
removes only the current occurrence. A sketch can be shared the same way.
Drag the dividers to resize. **Expand sketch** temporarily hides the other panes.
Use **+ Tab** then **Rename item** to rename one item in a group.

Only the sheet in the same tab can receive new bindings. Existing links keep
their original source when panes move apart. To change one, lasso the same
strokes and explicitly rebind. Saving and automatic recovery preserve the groups.

[All three items together](screens/combined.png)

## Two-minute demo

1. Open [DrawerSketch.thickmarks](../examples/DrawerSketch.thickmarks) in the
   Sketch build. The original prototype example opens with **Notes** beside
   **Sheet 1**. Use **Save As** to keep a copy for the older build. Choose
   **Combine** and add **Scratchpad** if you want to try all three panes.
   Enter `'Sheet 1'.B6 + 1 in` in the pad to see the extra inch separately.
2. Choose **Lasso label**. Circle just *Drawer front*. Leave a little space
   around the letters. The blue highlight shows exactly which strokes count.
   Press Esc to cancel, or lasso again to refine. Correct the phrase, use the
   word alternatives or type the label manually.
3. Choose **Pick in grid**, click B6, check the preview, then **Bind**. Typing
   B6 or a sheet-local alias works too. B6 contains `=B2-2*B4`. Its value is
   12 11/16 inches. Change B2 from 14 3/16 in to 15 in. The yellow value changes
   to 13 1/2 inches. Use **Undo** above the grid to restore it. This example calculates
   a span only. It makes no clearance allowance.
4. Lasso the same strokes to rebind or **Unlink**. The formula and handwriting
   survive. Undo the unlink. Lasso *Rail*, choose **Create parameter** and
   inspect A7,B7. **Bind** writes the label into A7 and selects blank B7.
   Type `7 in` there. Save, reopen and check both values.

[Recognition and review](screens/sketch-review.png) · [Live grid](screens/sketch-grid.png)

## Build and run

Use the Windows x64 developer PowerShell environment from [build.md](build.md).
The option defaults off. The ordinary core and desktop builds do not run npm.
For the prototype use MSVC 2022 17.10 or newer, Windows SDK with C++/WinRT,
Node 22.13+ and npm. Install matching Qt WebEngine, WebChannel and Positioning
modules into the same Qt 6.8+ desktop kit. With aqtinstall the additional
modules for the local 6.8.3 kit can be installed with

```powershell
aqt install-qt windows desktop 6.8.3 win64_msvc2022_64 --outputdir build/qt --noarchives -m qtwebengine qtwebchannel qtpositioning
```

From the repository root, with vcpkg and Qt set up, run

```powershell
$env:THICKMARKS_DEV='0'
cmake --preset release -B build/sketch -DTHICKMARKS_SKETCH=ON
cmake --build build/sketch -j 2
ctest --test-dir build/sketch --output-on-failure
cmake --install build/sketch --prefix "$pwd/build/sketch-ink-stage"
& .\build\sketch-ink-stage\bin\ThickMarks.exe
```

The separate build directory protects the regular Release configuration.
The local development build also used CMake's FETCHCONTENT_SOURCE_DIR_MINIZ
and FETCHCONTENT_SOURCE_DIR_CSV_PARSER pointing to the matching verified
downloads in build/release/_deps. The frontend build runs npm ci against
sketch/package-lock.json in the build tree, type-checks, bundles with esbuild
and generates bin/sketch.rcc. Keep that file with the executable.
No local server or network connection is needed after building.

## Boundaries and files

* `app/qml/Main.qml` hosts a split workspace and loads the optional
  `sketch/Sketch.qml` on demand. Expanding the sketch keeps the camera and
  review alive. Switching tabs ends the review. The grid undo buttons control
  sheet and binding edits. Excalidraw handles drawing undo while open.
* `app/src/main.cpp` initializes [Qt WebEngine Quick](https://doc.qt.io/qt-6.8/qtwebenginequick.html)
  before QGuiApplication. `app/src/sketch.cpp` sets a local request allowlist.
  Only the bundled page gets the [WebChannel](https://doc.qt.io/qt-6/qtwebchannel-index.html).
  The page disallows network requests, frames, new windows, arbitrary file
  access, paste into the drawing and dropped files. No sandbox switches.
  Use only the trusted installed resource bundle. Scenes are data.
* `sketch/editor.tsx` uses [Excalidraw 0.18.1](https://github.com/excalidraw/excalidraw/tree/v0.18.1/packages/excalidraw)
  with its public imperative API, viewport helpers, current freedraw geometry,
  onChange and a temporary SVG polygon. Pointer motion stays local. A completed
  change sends the nondeleted elements and their separate capture order.
  The lasso selects a stroke only when every sampled point is inside. A
  crossing outline with outside samples is excluded. A fully enclosed diagram
  stroke is indistinguishable from handwriting. Dots are eligible. A large or
  complicated loop may require a tighter selection. Coordinates are CSS pixels
  converted to scene space, with local stroke rotation around the bounds center.
* `app/src/ink.cpp` creates a fresh WinRT MTA on a worker, enumerates installed
  recognizers, prefers English and builds one [stroke](https://learn.microsoft.com/en-us/uwp/api/windows.ui.input.inking.inkstrokebuilder.createstroke)
  per trace. One translation and uniform scale preserve spacing. The
  [recognizer](https://learn.microsoft.com/en-us/windows/uwp/ui-input/convert-ink-to-text)
  returns word boxes and alternatives, sorted left to right. A cancellation
  flag, per-open token and selection revision guard delivery. There are no
  confidence scores or automatic language downloads. Handwriting is never run
  as a spreadsheet expression.
* The tab references its sketch by ID. Bindings point to the sheet ID and
  sparse cell ID. Insertions, moves and deletes follow the existing reference
  machinery. A missing identity displays #REF!. An absent source stroke hides
  its value. `Book::display` supplies formatted text. An event-loop timer
  coalesces changes and sends only changed links. No result is written into
  the scene. One structural command covers parameter creation and linking.
  Its suggested A/B pair starts after the last data row. Edit the comma-separated
  pair to use two other unused addresses. Creation rejects a leading equals sign.
* [Archive format](project-format.md) describes persistence. Images, frames,
  embedded content and linked elements are outside this prototype. Unsupported
  changes must be undone before saving. Single horizontal phrases only.
  Pen only blocks non-pen canvas input. **Finger pan** explicitly enables
  touch navigation in this mode. Leave it off for palm-first use.

## Replaying ink and manual checks

```powershell
$env:THICKMARKS_SHOW_FIXTURE='1'
build/sketch/app/ink_probe.exe tests/cabinet-ink.json
Remove-Item Env:THICKMARKS_SHOW_FIXTURE
& .\build\sketch-ink-stage\bin\ThickMarks.exe --smoke-test --check-sketch
```

The probe accepts an array of strokes, each an array of [x,y] numbers in capture
order. It prints words only with the explicit environment switch. To regenerate
the example, point THICKMARKS_NEW_SKETCH_SAMPLE to a nonexistent .thickmarks
path and run `build/sketch/app/thickmarks_ui_tests.exe inkJourney` with
QT_QPA_PLATFORM=offscreen and QT_QUICK_BACKEND=software. No fixture overwrites.

**Untested hardware pass** on HP OmniBook X Flip 14-fm0023dx and MPP 2.0.
Repeat at 100% and 150% Windows scaling. Enable Pen only, rest a palm before
hovering the pen and check for zero ink or selection. Draw and lasso with the
pen. Touch the canvas and lasso with a finger. Verify no new strokes. Enable
Finger pan, move the sketch, zoom with the editor and check overlay alignment.
Resize or rotate a stroke, delete it and undo. Pick B6, enter the edit with the
keyboard, save and reopen. Verify the board dimensions before using the plan.

## Verification on 24 December 2026

On Windows 11 x64 (Core i5-12400, MSVC 19.51, SDK 10.0.26100.0,
Qt 6.8.3, Ninja Release, Node 25.9.0 and npm 11.16.0) the initial local tree
passed core 1/1 and release 2/2. Final core passed 1/1, ordinary Release
2/2, and the enabled tree 4/4 including Windows Ink, Node geometry, the
Qt desktop journey and 45 Catch2 cases. The native staged Windows app reached
the React canvas with `--smoke-test --check-sketch`. The stage includes
QtWebEngineProcess.exe, resources, locales, the WebChannel and WebEngine QML
plugins, notices and sketch.rcc. Ordinary deployment was separately checked
for the absence of the sketch bundle and WebEngine/WebChannel files.

Windows listed Microsoft English (US) and English (Canada) Handwriting
Recognizers. The unpackaged probe returned **Hi** for the five-stroke fixture.
With a small word gap it read **Drawerfront**. It returned **Drawer front** as
two words for the checked-in fixture. The embedded Qt replay also proposed
**Drawer front**. Capitalization and segmentation varied across replays.
Tests allow different suggestions. A missing-language response and out-of-date
replies were simulated separately. No language pack was removed.

The Qt mouse test drew the rectangle, Drawer front and Rail, selected 13 of 19
strokes, corrected a typo and picked B6 in the real table. It checked 12 11/16
inches, 13 1/2 after editing B2 and the initial value after undo. The native
request count stayed at one. It also exercised unlink, blank B7, rebind, duplicate
labels, invalid requests, decimal formatting, row operations, #REF!, #DIV/0!,
saving, reopening, pan, zoom, reselecting the same strokes and cancellation.
The tests caught a first-key grid timing bug, accidental ink under the lasso
and coalesced pointer samples. These were fixed. The offscreen Chromium process
reported GPU context warnings. The rendered and inspected software tests passed.
Synthetic touch events tested blocking and deliberate pan. They do not verify
tablet drivers, physical pen input or palm rejection.

Warm startup medians were **244 ms ordinary** and **269 ms enabled**. The
observed difference was 25 ms in this run. Ranges overlap. This includes the
scratchpad result and process teardown, with no sketch open. In the same
developer shell, set QT_QPA_PLATFORM=offscreen and QT_QUICK_BACKEND=software.
Use PowerShell Measure-Command around each executable's `--smoke-test | Out-Null`,
alternating the first executable in each pair for eight pairs. Drop the first
pair. Times in ms were 279, 283, 301, 238, 242, 244, 208 and 397, 290, 297,
241, 226, 255, 269 respectively.

## Change map

* CMakeLists.txt, app/CMakeLists.txt and app/Sketch.cmake gate, build and deploy
  the optional desktop components. The sketch directory holds the npm manifest,
  lockfile, build script, Qt view, page, styles, TypeScript and geometry tests.
* core/include/thickmarks/project.hpp and core/src/{project,sheet,views}.cpp
  hold sketch documents, archive members, validation and tab membership.
* app/src/{main,grid,workshop,sketch,ink} and app/qml/{Main,Spreadsheet}.qml
  integrate the editor, worker, split view, commands, save barrier and grid.
* tests/{project,ui,ink_probe}.cpp, tests/{ink-fixture,cabinet-ink}.json,
  examples/DrawerSketch.thickmarks, docs/screens/sketch-*.png and the associated
  architecture, format, licensing and build notes cover regression and replay.
