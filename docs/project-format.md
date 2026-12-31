# Local files

A project is a ZIP written with miniz DEFLATE (tiny members can be stored).
manifest.json holds format ThickMarks, version 1, project id/name, display defaults
and an ordered documents array. Each document has id, type, name and formulas.
For example, a scratchpad with id a81f uses scratchpads/a81f.txt and a spreadsheet
b912 uses spreadsheets/b912.csv plus metadata/b912.json. Paths never contain titles.
UTF-8 text is authoritative. No compiled programs or calculated values are saved.

The [Workbench example](../examples/Workbench.thickmarks) contains five documents.
A minimal one-pad manifest looks like this. Its matching entry is
`scratchpads/6baeab9cf6438176398032cdc6dc7db3.txt`.

```json
{
  "format": "ThickMarks",
  "version": 1,
  "id": "2a325bdb458bacecefdc1703c8b7c9f0",
  "name": "Workbench",
  "defaults": {"unit": "", "divisions": 16, "rounding": 0},
  "documents": [
    {"id": "6baeab9cf6438176398032cdc6dc7db3", "type": "scratchpad",
     "name": "Design Calculations", "formulas": true}
  ]
}
```

Sheet metadata holds dialect, identities, aliases, formats, rowIds, columnIds,
views and history. See [cell semantics](spreadsheet.md) and [progress
records](spreadsheet-views.md). The formulas flag keeps imported fields inert
when a standalone table becomes a project.
Each [counter](spreadsheet.md#counters) stores its goal formula and current
count as JSON in a single CSV field. Only cut history needs view metadata.

No extraction to disk. Only expected entries are consumed. Duplicate or unknown
entries, unknown JSON keys, missing fields, bad checksums, invalid IDs, encrypted
data and unsupported versions are errors. Maximum 1024 documents and 128 MiB
compressed or expanded. Save by writing a sibling then replacing the destination.
External paths, CAD binaries and rendered previews stay outside v1. A future reader should
validate before migrating in memory and save a separate copy for incompatible versions.

Plain UTF-8 .thickmarks remains a legacy pad. .thickscratch is standalone UTF-8.
ZIP signatures trigger archive validation. Choose Save As Project and a new path
to migrate a text pad or standalone table. The original stays intact.

Explorer passes a local path to the application. Explicit launches open that
file through the normal Open path, including legacy text detection. An existing
recovery file stays available to the next launch without a path.

With no file or recovery pending, the desktop resumes QuickPad.thickscratch
in its application data directory. A separate lock limits it to one editor.
It saves atomically after 650 ms idle and on normal exit or switch. Clearing
saves an empty pad. Its undo history stays in memory. Save As and adding a tab
leave the local pad independent of subsequent edits.

Autosave for a named project is opt-in each time it opens. It saves committed
edits after a 650 ms pause and flushes on switch or close. The app compares the
current file contents with the last load or save before an automatic write.
A changed or unreadable file stops autosave and retains the edits. Autosave
does not apply to CSV, TSV or named text files.

Desktop saves use QSaveFile. For other unsaved work, after 650 ms idle the window
holding the application data directory's recovery lock writes
`recovery.thickmarks` there. Additional windows warn that manual saves are
needed. Standalone pads recover as text. Tables and projects recover as archives
so the session can restore metadata. Restored work opens without a destination
path. A successful save or an explicit discard removes the recovery copy.
If recovery fails, the window preserves the unreadable file and disables
recovery writes. Save new work manually in a separate file.

## Tabs and sketches

An optional root member `tabs.json` is an ordered array of arrays of document
IDs. For example, `[["abcd","ef01"],["fe23"]]` groups the first two items.
Each document appears at least once. A document may appear in many tabs.
Each tab contains one to three items of different types. Empty groups, repeated
kinds in a single tab, unknown IDs and omitted documents are errors. The limit
is 4096 tabs. With no layout member each item gets its own tab in manifest order.
Pane sizes and temporary expansion are local UI state. Grouping applies within
one project. Plain files retain their existing save and migration behavior.

A document with type `sketch` uses its manifest ID for both members.

* `sketches/<id>.json` contains nondeleted Excalidraw elements and an array
  named `order` of freedraw IDs in capture order. The scene limit is 8 MiB.
* `bindings/<id>.json` has version 2, sketch ID, an empty file-level sheet
  field and a bindings array. Each binding holds id, sketch, sheet, cell,
  label, strokes, dx and dy. The offset is in scene units relative to the
  right midpoint of the ink bounds. Each sheet ID must identify a project
  spreadsheet. Its metadata.identities resolves the cell. A missing cell ID
  survives deletion so a replacement at that address cannot acquire the link.
  Missing strokes hide the value. Regrouping never redirects existing links.

The reader promotes the old spreadsheet `sketch` views and version 1 bindings
in memory, retaining all scene and link IDs. The first sketch on a sheet opens
beside it. Further sketches start in separate tabs. Duplicate names gain numeric
suffixes. Opening leaves the original file untouched. Saving writes the new
representation. Use Save As to keep a copy for previous builds.

The outer manifest remains version 1. Builds predating shared tabs reject repeated document IDs. Older readers reject new document types
and unknown members. Current builds with the editor disabled preserve sketches
and display a message. Plain CSV and TSV contain no sketches.

## Optional inspection

An optional root `inspection.json` stores one authored view. It contains title,
model, axis (width or depth), fraction within assembly bounds, zoom, focus (field key),
fields and parts. Field keys are FreeCAD aliases with sheet and cell IDs and an
input flag. Part keys are object names with sheet and row IDs and a display color.
Unbound IDs can be empty. Deleted IDs remain unresolved until explicitly rebound.
See [the generator](../authoring/fixtures.mjs). Older readers reject this new
member. Projects without it retain the existing representation. No local paths,
executable code, computed dimensions or CAD cache are stored in the project.

## Disposable FreeCAD sync log

A named project can have a sibling `<stem>.sync.json`. It is never a ZIP member.
Opening a project does not start FreeCAD. Opening the inspector refreshes a staged
copy of the linked model with live writes disabled.

The JSON root has version 1, the archive projectId and a links array. The desktop
currently manages the entry with id `inspection`. It preserves other entries on
updates to that file. Each managed entry records:

- path relative to the project directory where possible, and FreeCAD documentId
  from the document UID. A replacement at that path needs explicit linking.
- revision and history, with at most 100 recent events. Changes by alias contain
  numeric from/to values, unit mm, operation and UTC timestamp on the event.
- lastSync after a successful full comparison or push. Includes revision, UTC
  timestamp, unit mm, alias values, SHA-256 modelHash of the FCStd file and
  projectHash of the compact JSON snapshot of mapped values. Sheet formulas
  stay in the archive. Importing one input records an event without advancing
  this baseline. Conflicts and failed jobs do not advance it either.

QSaveFile commits the log independently of the project and model. If the file is
missing, damaged or belongs to a different project, the sheets and saved mappings
still work. Move damaged files aside and choose Link to rebuild the association.
No history can be recovered from an absent log. See [inspection](pullout.md).
