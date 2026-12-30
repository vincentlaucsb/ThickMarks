# Spreadsheet storage

csv-parser 508bd863 (CMake SHA-256 pin) is used through its C++ headers.
Sheet owns an unkeyed csv::DataFrame<> behind a private implementation.
Reader rows are transient during import. The facade indexes columns by the
name table even for positional access and insert_row requires an exact width.
Use synthetic internal names and padded records with original widths retained.
Read a proxy immediately into an owned string. Never keep row or cell proxies
past a mutation. The positional CSV test exercises short rows, edits after
reader destruction, column deletion and serialization with DelimWriter.

All rows are data. Input is UTF-8. Supported delimiters are comma, tab,
semicolon and pipe with double or single quote. Preserve BOM, LF/CRLF style,
final newline and field text. Quoting is normalized. Plain files contain no
formatting, persistent IDs, views or history. Keep external formulas inert
until explicitly enabled and use Save As Project for metadata.

## Counters

Enter `=COUNTER(6)` or wrap a calculation such as `=COUNTER(B2*2)`.
**Edit → Turn into counter** wraps the selected number or formula.
The goal must be a unitless whole number from 0 to 2,147,483,647.
New counters start at zero. Click **+** or press Space to add one, use
**−** or Shift+Space to subtract one, and click **↺** to reset. Undo and
redo work for each action. Lowering the goal preserves completed work.
You can add more once the count is below the goal.

If A1 shows 2 of 6, `=A1` gives 2, `=COUNTER_TOTAL(A1)` gives 6 and
`=COUNTER_REMAINING(A1)` gives 4. Remaining never goes below zero.
The formula bar shows `=COUNTER(6)`. A CSV stores both values in one
field, quoted here for the default comma dialect.

```csv
"{""counter"":""=COUNTER(6)"",""current"":2}"
```

On reopening a trusted standalone CSV, choose **Edit → Enable formulas**
to activate the counters.

## Formula recalculation

Positions are zero-based internally, A1 through XFD1048576 in source. A rectangle
is limited to 10 million fields. Case-sensitive aliases are local, unique,
cannot shadow addresses, constants or units and allocate an ID on demand.
Cell formatting and IDs use sparse address keys. A cell assignment updates
the frame directly without reimporting or serializing any CSV.
Book derives programs from formula Load operands and indexes both inputs and users
across all sheets. Batch edits update changed edges, walk affected users, then
evaluate prerequisites first using an explicit DFS stack. Cycle diagnostics include
the path. A malformed source stays editable. Unrelated branches retain cached results.
Structural edits rebind globally. Dollar signs lock axes on copy only. A move follows
references to moved cells. Insert inside a range expands it, delete contracts it,
deleting its last cell emits #REF!. Sheet and alias renames rewrite token spans.
Quoted sheet names escape apostrophes by doubling them. Invalid, untokenizable source
cannot be safely rewritten. Range expansion is bounded at one million operands.
Qt Grid owns the book. A virtual TableView displays only loaded delegates.
Unsorted edits notify changed indices. Sort and filter build presentation row
maps and reset the view. F2 edits source, Escape cancels, Tab and Enter commit.
Use Shift + arrows or drag to select, Ctrl+C/X/V for TSV, Ctrl+D to fill down,
Ctrl+F to search, Ctrl+Z/Y for grid history. Cut moves on paste within one
unsorted sheet. Cross-sheet moves and noncontiguous moves are unsupported.
Cell edits use inverse batches. Structural operations use a project snapshot.
Adding a document clears grid history. Combining, separating and moving tabs
preserves it. The scratchpad uses TextEdit undo. A combined tab updates its pad
after cell edits and structural changes, including sheet renames.
A worker receives qualified numeric inputs by value. No reverse dependency.
