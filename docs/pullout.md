# See the bottom before cutting

Choose **▾ next to Open → New workshop project → Workbench pullout — recessed OSB bottom**.
Or use **New from template** with [the file](../examples/WorkbenchPullout.thickmarks).
Each opens an independent unsaved project. **Save as template** writes a new native
file, clears cut history and resets counters and editable completion cells. It leaves
the open project and its progress alone. Opening a project normally keeps its progress.

## Start at the bench

These dimensions illustrate the arithmetic. Measure your own materials and check the
slide manufacturer's requirements. Read **Start here**, then edit column B in **Sizes**.
Scratchpad references read snapshots from the sheets. Change the sheet to change a cut.

* Correct Opening between the mounting faces. At 22⅜ in and ½ in per slide, the outside is 21⅜ in.
* Correct Stock for the actual wall material. Try 18 mm. All four thicknesses follow
  Stock. The paired cuts assume uniform thickness. Undo each change to return to ¾ in.
* Full-length sides surround the front and back. The inside measures 19⅞ × 18½ in.
  Groove each inside face ¼ in deep, starting ¼ in above the bottom. GrooveWidth
  is vertical. PanelStock measures the OSB separately. Both start at ½ in.
  Set the two end recesses to 0 in for side grooves only. Panel depth becomes 18½ in.
* WidthClearance and DepthClearance apply once per axis. Zero is for the arithmetic
  test. Try 1/16 in total width clearance for 20 5/16 in, leaving 1/32 in per root.
  Reset. Changing only LeftRecess to ⅛ in gives 20¼ in. Reset again.

Open **Parts** and choose **Workshop**. Expect two 20 × 3 in sides, two 19⅞ × 3 in ends
and one 20⅜ × 19 in bottom. The **Workshop** sheet holds the separate task checklist.
Recording a cut before changing its size keeps the original measurement for review.

## Inspect bottom

The sheets and checklist work offline without CAD. To inspect geometry, use a local
Python interpreter with FreeCAD, Part and Spreadsheet available in isolated mode.
On Windows discovery checks FreeCAD folders under Program Files. Alternatively set
`THICKMARKS_FREECAD_PYTHON` to the absolute interpreter path before launching.
Tested with FreeCAD 0.20.2 on Windows. Use trusted, self-contained local FCStd files.
Keep the file closed in other editors while pushing. Unsaved external changes are invisible.

1. Click **Inspect bottom** in the toolbar or the ▾ menu. Click **Create model** and
   choose a new .FCStd. Wait for **Recomputed**. The default view cuts vertically
   across the width halfway back. The screen shows only the cut surfaces.
2. Enable **Live push**. Keep PanelWidth selected. Replace its expression with
   `=ClearWidth - LeftRecess - RightRecess` and press **Apply**. With zero allowances,
   the cut changes to 19⅜ in immediately. The next section shows ¼ in to each inside
   face and ½ in to each groove root. The side walls stay put.
3. Press **Undo**. The bottom returns to 20⅜ in. Try **Near edge**, **Far edge**
   or **Front to back**. Drag to pan, scroll to zoom. **Orbit** shows the mesh.
   Choose a part to see its sheet address. Click that address to select the row.
   **Measure** returns to assembled positions. Click two edges in a section for
   their estimated minimum separation in inches and mm. Zoom in for small gaps.
4. Optionally set **Checks.A2** to TRUE and repeat. The message and comparison in
   C2 come from this document. Set A2 back to FALSE to remove the message.
   Recompute reports the state of the model. You decide how the parts should fit.

![Addition, both edges in the grooves](screens/drawer-add.png)
![Subtraction at the same scale, both edges stop short](screens/drawer-subtract.png)

The same run from an empty spreadsheet produced
[addition](screens/drawer-custom-add.png) and [subtraction](screens/drawer-custom-subtract.png).

## Use your own sheet

Start a spreadsheet and save as a project. Enable formulas only for trusted data.
For an example, supply the 17 length aliases in [the model definition](../cad/pullout.json).
Use actual measurements for inputs. For outputs you can supply independent wall
thicknesses, an outside width and distance between the sides, and compute your panel
in any cells. For example, `=LeftRecess + RightRecess + ClearWidth - WidthClearance`
uses an extra user-defined allowance. The [freeform test](../tests/ui.cpp) builds
such a sheet from blank cells.

Choose **▾ → Bind pullout model**. Unique matching aliases bind once. For any other
names select the cell in the main grid, choose the CAD alias in the inspector and
use **Bind selected cell**. Repeat for unbound fields. The mappings follow cell IDs
through alias changes, sorting and insertion. Map your own cut list in the grid.
Select a cut row and an object, then **Bind selected row**. Multiple instances
can share one row. Save your project to retain mappings.

Use **Link** for a compatible existing model. **Refresh** reads the file and
recomputes a staged copy. **Push** writes all mapped lengths after a successful
recompute. **Import input** replaces one selected differing literal input, with
confirmation. It preserves formulas. Refresh for another input. If both sides changed,
compare the displayed values. Import the CAD input or explicitly **Keep sheet** to
replace differing CAD values. Push again after import to update derived sizes.
## Reopen a linked project

Save the project once. Keep its companion file beside it, for example
`Right.thickmarks`, `Right.sync.json` and `Bottom.FCStd`. Move the folder together.
**Inspect bottom** reopens the saved link and compares the model with the sheet
without writing to FreeCAD. Live push starts off. Use **History** to see the last
100 sync events, with changes in mm. Refreshing unchanged values on an unchanged
model adds no event. A new link treats differences as requiring review.

![Sync history after editing and undoing the bottom width](screens/sync-history.png)

**Unlink** clears the association and history while retaining the model and
project mappings. Saving a linked project under another name keeps the same model
and rebases the relative path. Use **Save as template** for an unlinked copy.
Deleting the sidecar loses the history and the last common values. Choose **Link**
to compare again. If the sidecar is damaged or belongs to another project, move it
aside before rebuilding. Avoid loading models or sidecars from untrusted sources.

During pending, failed or cancelled jobs the previous preview can remain visible
with its old revision. Correct the indicated field via the address beside its alias,
or inspect the named object or alias in FreeCAD. Refresh after fixing the model.
Relink a moved file. No external file is replaced by a failed recompute.

## Model contract

[The generator](../cad/pullout.py) creates Spreadsheet aliases and parametric
FreeCAD solids. Positive X runs left to right, Y front to back, Z up. The origin
is the front left bottom corner. The adapter exchanges lengths in mm. The Book
retains exact values up to the CAD boundary. The generated model centers Bottom
between opposing groove roots independently along X and Y. Its actual extents
come from PanelWidth, PanelDepth and PanelStock. Wall slots depend on machining
inputs and wall sizes alone. The broader example also exports its upstream inputs
and derived values so a measurement can be imported. ThickMarks owns the formulas.
Use matching internal object names, dimensions and spreadsheet aliases when linking.

The preview targets small solid models. FreeCAD slices at the saved fraction of the
assembly bounds. Qt draws the section wires and depth-tests mesh triangles in orbit.
Use sections for inspecting the joint. Edge measurements use discretized section lines, with 0.01 mm deflection.
There is no assembly inference, fit test or interference detection.

## More plans

| Plan | Corner assumption | Bottom |
|---|---|---|
| [Butt](../examples/ButtBox.thickmarks) | Uniform ¾ in walls with the ends between the sides | Two side grooves |
| [Pocket](../examples/PocketBox.thickmarks) | Same cuts, pocket fasteners through ends, check jig and screw length on scrap. Drilling is a checklist operation. | Two side grooves |
| [Deep](../examples/DeepRecess.thickmarks) | Uniform 1 in walls and butt corners | Four independent ½ in recesses |
| [Quarter](../examples/QuarterJoint.thickmarks) | True ½ in walls only. Side dados ¼ in wide and deep, starting ¼ in from the ends. Rabbet the outside of each end piece to leave inside tongues. End blanks are 20⅞ in including both tongues. | Separate grooves for ¼ in plywood |

The quarter example uses the [locking rabbet arrangement](https://www.woodsmith.com/article/locking-rabbet-joint/).
Its fixed setup assumes true half-inch stock. The independent FreeCAD test samples
36 points through the four corners above the bottom grooves. Test on scrap before use.

## Repeat the checks

From the [build environment](build.md) on Windows, with dependencies already installed,
the paired screenshots can be captured using the following PowerShell commands.
For legible text use a folder containing the regular and bold Arial fonts.
The build commands leave the user installation untouched.

```powershell
$env:THICKMARKS_DEV='0'
cmake --preset core -DTHICKMARKS_BENCHMARKS=ON
cmake --build --preset core -j 7
cmake --build --preset core --target thickmarks_authoring
ctest --preset core
cmake --preset release
cmake --build --preset release -j 8
ctest --preset release
npm test --prefix authoring
npm run build --prefix website
npm test --prefix website
py tests/test_cad.py
& 'C:\Program Files\FreeCAD 0.20\bin\python.exe' -I tests/test_cad.py
$env:QT_QPA_PLATFORM='offscreen'
$env:QT_QUICK_BACKEND='software'
$env:QT_QPA_FONTDIR="$pwd/build/fonts"
$env:THICKMARKS_TEST_CAD='1'
$env:THICKMARKS_SHOT="$pwd/build/drawer"
build/release/app/thickmarks_ui_tests.exe drawerInspection syncReopen -o build/cadtest.txt,txt
```

[Core tests](../tests/drawer.cpp) cover exact dimensions, review and archive
round trips. [Qt tests](../tests/ui.cpp) run template and binding checks without
FreeCAD by default. The optional run above creates temporary models for both journeys,
edits the width in the inspection window, captures assembled sections, exercises
live undo, and tests conflicting updates from two projects. [Adapter tests](../tests/test_cad.py)
use ordinary Python for diff and simulated recompute errors. The integration cases
require FreeCAD. The [generator](../cad/pullout.py) runs only at model creation.
The [adapter](../cad/adapter.py) operates on staged copies.
