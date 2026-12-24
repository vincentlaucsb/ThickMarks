# Build a drawer cabinet

Start with [Workbench.thickmarks](../examples/Workbench.thickmarks) using Open.
For an independent copy, choose Save As from the menu beside Open. To generate
a new example, run `build/release/thickmarks_example MyBench.thickmarks` from the
repository root. It refuses to overwrite an existing file. Geometry and formulas
are reproducible. Each generated project has new identities.

1. **Design Calculations** reads dimensions from Parameters. It calculates the
   opening, drawer box width and side length. Change a parameter once to update
   the dependent calculations.
2. On **Parameters**, change B3 from 24 in to 25 in. The side length on **Drawer
   Cut List** becomes 23 inches. Select C3 and open Measure to see the exact front
   length of 11 11/16 inches and its decimal and metric equivalents.
3. In the upper left, change Grid to **Workshop**. Tap + four times on Drawer
   sides. The grid now contains 4 in G2. You can undo a mistaken tap.
4. Change Parameters B3 to `23 1/2 in`. Return to Drawer Cut List and select
   Workshop. The four earlier sides were recorded at 23 inches. The new
   requirement is 21 1/2 inches. Check the actual pieces before choosing
   **Checked · retain** or **Reset count**. Undo the review action to return to
   the warning. Save and reopen to verify the count and warning.
5. Open **Hardware Shopping List** and select Shopping to record purchases.
   The Remaining column in Grid updates. On **Assembly Checklist**, choose
   Assembly and try a checkbox, a counter and Hide done.

## Bring your own list

Open [Parts.csv](../examples/Parts.csv). Edit raw fields directly and use Save
to write the CSV, or keep the original intact by choosing **Save As Project**
before saving. Map a cut list with **+ View**, choose a name, confirm that the
first row contains labels and review the proposed role assignments. Existing
counts have no verified dimensions until you check them. If your file has no
completion field, explicitly request one. Only enable imported formulas for
trusted data from the Edit menu. Use Open with delimiter for other dialects.

## Desktop captures

[Scratchpad](screens/scratchpad.png) · [Project](screens/project.png) ·
[Grid](screens/grid.png) · [Measurement inspector](screens/inspector.png) ·
[Workshop](screens/cuts.png) · [Review](screens/review.png) ·
[Checklist](screens/checklist.png) · [Small workshop](screens/small.png) ·
[Small grid](screens/smallgrid.png)
