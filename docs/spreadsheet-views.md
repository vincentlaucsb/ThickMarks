# Spreadsheet views

A view has a unique name per sheet, type, explicit header choice, role-to-column
ID mapping and optional ordered row IDs. The grid remains authoritative. Use
+ View to map columns, optionally adding a missing Completed column. Reuse a
name to remap it. Imported rows remain data unless the view explicitly skips
the first row. New metadata calls for Save As Project. A deleted column raises
a remapping error instead of silently targeting a different column.

Projection resolves IDs at action time. Presentation filtering and sorting
never rewrite source order. Reordering stores only the view order. Labels
can repeat. A Completed cell can contain a [counter](spreadsheet.md#counters).
If Quantity is mapped, use it as the goal so the two agree. For instance,
the Workbench example uses `=COUNTER(F2)` in G2. The grid and the cut list
update the same count and record the dimensions at each cut. Other formulas
are read-only through mapped controls. Edit their source in the grid.
Grid, cut and checklist edits share one undo history.

## Cut progress

Validate each mapped dimension as a positive length and each count as an exact
nonnegative whole number. A missing quantity means one. Fence grouping keys use
normalized lengths before display rounding. Each counter edit appends a record
under row ID / completion column ID with count, action, canonical dimensions and
a readable measurement. Undo removes the event, redo restores it. Reset appends
a zero event, preserving earlier records. A mismatch or unverified imported count
is excluded from compliant totals pending explicit review. Retaining acknowledges
the current requirement. A reduced quantity never clamps an existing count.
A grid change to a count without matching history requires review. The archive
stores history separately from editable quantities. Bulk reset covers all rows
in that view including hidden ones, skipping computed and invalid rows.

## Checklist

Use a checkbox for a quantity of one, including an empty or omitted quantity.
A boolean Completed field keeps TRUE/FALSE. Integer progress supports repeated
tasks. Space toggles or increments the focused item. Edit labels and notes in
place or change other fields in the grid. Use the row menu to move items in
plan order. Hide done and label search affect only presentation.
