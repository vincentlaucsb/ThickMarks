# Authoring ThickMarks projects

Download [the offline kit](https://vincela.com/thickmarks/downloads/authoring.zip).
Extract into an empty folder. With Node 24 in that folder, run any of these once
(the writer refuses to overwrite files). No npm install or network needed.

```sh
node generate.mjs cigar-box box.thickmarks
node generate.mjs drawer-cabinet cabinet.thickmarks
node generate.mjs cigar-box.json custom.thickmarks
```

Or save as `plan.mjs` beside [thickmarks.mjs](https://vincela.com/thickmarks/downloads/thickmarks.mjs)
and run `node plan.mjs`.

```js
import { writeFileSync } from "node:fs";
import { buildProject } from "./thickmarks.mjs";
const project = { version: 1, name: "Shelf", parameters: { Span: "46 in" },
  scratchpads: [{ name: "Layout", text: "width = Parameters.Span\nwidth / 3" }],
  sheets: [{ name: "Parts", formulas: true, rows: [["=Parameters.Span / 3"]], aliases: { A1: "ShelfWidth" } }]
};
writeFileSync("shelf.thickmarks", buildProject(project), {flag:"wx"});
```

[projects.mjs](https://vincela.com/thickmarks/downloads/projects.mjs) exports
`cigarBox({Width:12})` and `drawerCabinet({Width:30,Drawers:4})`. Pass either result
to buildProject. Dimensions are decimal inches, Drawers is a count. Read the Design
pad and check clearances, positive sizes, hardware and waste before cutting.

## JSON fallback

If you can't run code, return only a JSON object like this for
[Create](https://vincela.com/thickmarks/create/) or `buildProject(parseProject(jsonText))`.

```json
{"version":1,"name":"Shelf","parameters":{"Span":"46 in"},"sheets":[{"name":"Parts","formulas":true,"rows":[["=Parameters.Span / 3"]]}]}
```

- Use the [declarations](https://vincela.com/thickmarks/downloads/thickmarks.d.mts) and
  [full example](https://vincela.com/thickmarks/downloads/cigar-box.json). Supply
  version, name and at least one of parameters, scratchpads or sheets. Use unique
  keys and single-line document names without #. Parameters creates a sheet named
  Parameters with up to 256 named values. Use names like BoxWidth for parameters
  and aliases (uppercase then lowercase then one or more ASCII letters or digits,
  excluding units). Aliases map existing A1 addresses to names.
- Each sheet needs name, formulas and rows of strings. Set formulas to false for
  untrusted tables. In enabled sheets use = for formulas, e.g. `=Parameters.Span - 2 * B2`.
  Scratchpad lines run top to bottom and can read sheets. Sheets cannot read pads.
  See [math](https://github.com/vincentlaucsb/ThickMarks/blob/master/docs/expression-compatibility.md).
- Optional sheet view requires a header and data in fixed order. Use
  `"view":"cutlist"` for label, material, length, width, thickness, quantity, completed.
  Use `"view":"checklist"` for label, quantity, completed, notes. Start completed at
  "0" or "FALSE" for a checkbox. Use plain counts for progress. No counter conversion,
  history, custom layout, sketches or arbitrary metadata.
- Limit input to 256 KiB, 64 documents, 2048 rows per sheet and 26 columns.
  Unknown fields fail. Formula text passes through unchanged. Only the desktop
  engine checks math, references, cycles and units. Review results there.

## Copy this prompt

> Use https://vincela.com/thickmarks/downloads/README.md to make a ThickMarks project
> for my shelf. Ask for missing dimensions, name the parameters and show the joinery,
> clearance and kerf assumptions. Use only documented formulas. If you can run Node,
> use the offline kit and attach the .thickmarks file. Otherwise return only compatible
> version 1 JSON for https://vincela.com/thickmarks/create/. Never invent calculated results.
