# ThickMarks architecture

At 4b0b2ce the Qt Quick Main editor sends every text revision to Documents (QSaveFile,
locked debounced recovery, one text file) and Pad (a cancellable QThread worker).
Scratchpad caches line programs and evaluates a changed suffix in order with a fresh
variable map. lexer.cpp recognizes compound units and fractions. parser.cpp is a
precedence parser compiling postfix Instructions, including Load. Quantity combines
Dimension exponents and a preferred unit over exact Boost rationals or 50-digit decimals.
units.cpp owns conversions, format.cpp and Inspector/Tape own presentation.
Markdown consumes published lines. The root CMake target and Catch2 work without Qt.
CI also runs Qt offscreen, packaging, format, coverage, sanitizers and fuzzing.

## Implemented architecture

Project owns ordered named documents and settings. Spreadsheets compose csv-parser
storage with sparse metadata. Project-wide dependency edges bind compiled operands.
Grid, checklist and cut list go through the same edits. Scratchpads consume a snapshot
of sheet values and never supply spreadsheet prerequisites. Do not pass live mutable
project state to the pad worker. Keep Qt, transports and filesystem UI out of math.

The original tree has no AGENTS instructions, project model, native ZIP, Glaze or
production CSV dependency. Its optional CSV test expects a sibling checkout with
GCC 16 C++26 reflection, no pin. Use a published pin and ordinary headers for C++23.
The existing .thickmarks extension means plain text, so preserve it by content.

Project and Document in project.hpp own authoritative content. project.cpp uses
Glaze and miniz only at the file boundary. Sheet owns a csv::DataFrame and keeps
proxies local. Book compiles Load and Gather instructions and owns the project
graph. references.cpp adjusts addresses using compiled token spans. functions.cpp
owns the function catalog and math. Projection resolves named view column and row
IDs. Edit batches carry optional cut records and reversible shape changes.

Documents chooses text, table or archive, uses QSaveFile and schedules recovery.
A launch path takes precedence over the default local pad and any pending recovery.
The local pad has a separate writer lock. Named project autosave is opt-in.
Its Grid is a QAbstractTableModel owning a Book, source row order maps and grid
history. The Quick spreadsheet loads on demand. A worker-local Scratchpad consumes
immutable copies of referenced project quantities with the current source revision.

Optional inspection metadata maps sheet and row identities to model names.
The ordinary desktop and core need no CAD runtime. The desktop creates Cad on
demand. It stages the trusted local document and bundled adapter in a private
directory, converts Book lengths to mm and runs the configured Python with
FreeCAD in a separate process. The example generator owns the solid definitions.
Qt Quick draws section wires in a Canvas and depth-tests triangles in OrbitSurface.
This avoids a second browser runtime or GLB conversion in the standard build.
Documents supplies the project path to the desktop adapter. CadSync owns the
optional adjacent sync log, separate from project serialization and grid undo.
Opening the inspector refreshes the remembered file on demand. No application
startup job reads geometry or pushes a model.
See [inspection](docs/pullout.md) and [scope](docs/roadmap.md).

See [scope](docs/roadmap.md), [format](docs/project-format.md),
[grid](docs/spreadsheet.md), [math](docs/expression-compatibility.md) and
[views](docs/spreadsheet-views.md).

Project.tabs groups document IDs independently of the document list. A given
ID can appear in several tabs. Each tab allows one pane per document type.
The Files pane navigates and edits membership without duplicating content. Grid selects
the active sheet, pad and sketch separately. The native table and pad worker keep
their original edit paths even when their panes are visible together. Sheet value
changes refresh the worker snapshot. Tab arrangements survive spreadsheet undo.

The [Windows sketch prototype](docs/sketch.md) edits sketch documents.
Each sketch owns opaque scene JSON and identity-based links. Grid snapshots the
bindings and preserves later ink across sheet undo. Only the opt-in desktop target
links Qt WebEngine and Windows Ink. The editor receives formatted deltas from
Book through SketchBridge. It never receives a mutable sheet or formula evaluator.
