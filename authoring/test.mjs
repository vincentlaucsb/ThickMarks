import assert from "node:assert/strict";
import { unzipSync } from "fflate";
import { buildProject, parseProject, maxBytes } from "./dist/thickmarks.mjs";
import { cigarBox, drawerCabinet } from "./dist/projects.mjs";

const sample = cigarBox();
assert.throws(() => cigarBox({ Width: 0.3 }), /cleats/);
assert.throws(() => drawerCabinet({ Depth: 2 }), /slides/);
assert.deepEqual(parseProject(JSON.stringify(sample)), sample);
assert.throws(() => parseProject("{"), SyntaxError);
assert.throws(() => parseProject(" ".repeat(maxBytes + 1)), /256 KiB/);
assert.throws(() => drawerCabinet({ Drawers: 1.5 }), /whole number/);
assert.throws(() => cigarBox({ HeightInches: 2 }), /Unknown dimension/);
for (const [change, pattern] of [
  [{ version: 2 }, /version/],
  [{ tabs: [] }, /tabs/],
  [{ name: "\0" }, /name/],
  [{ parameters: { A1: "4" } }, /A1/],
  [{ parameters: { Width: 5 } }, /Width/],
  [{ scratchpads: [{ name: "Parameters", text: "" }] }, /unique/],
  [{ sheets: [{ ...sample.sheets[0], view: "sketch" }] }, /view/],
  [{ sheets: [{ ...sample.sheets[0], rows: [["x"], ["y"]] }] }, /length/],
  [{ sheets: [{ ...sample.sheets[0], aliases: { Z1: "Span" } }] }, /Z1/],
  [{ sheets: [{ ...sample.sheets[0], history: {} }] }, /history/],
  [{ sheets: [{ ...sample.sheets[0], formulas: 0 }] }, /formulas/],
]) {
  assert.throws(() => parseProject(JSON.stringify({ ...sample, ...change })), pattern);
}
const files = unzipSync(
  buildProject({
    version: 1,
    name: "Import",
    sheets: [
      {
        name: "External",
        formulas: false,
        rows: [["=unknown(1,2)", '¼"\n⅜']],
        aliases: { A1: "RawValue" },
      },
    ],
  }),
);
const doc = JSON.parse(new TextDecoder().decode(files["manifest.json"])).documents[0];
assert.equal(doc.formulas, false);
assert.equal(
  new TextDecoder().decode(files["spreadsheets/" + doc.id + ".csv"]),
  '"=unknown(1,2)","¼""\n⅜"',
);
console.log("Authoring checks passed");
