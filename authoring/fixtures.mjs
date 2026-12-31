import { readFileSync, writeFileSync } from "node:fs";
import { createHash } from "node:crypto";
import assert from "node:assert/strict";
import { zipSync, unzipSync, strToU8, strFromU8 } from "fflate";
import { plans } from "./examples/drawer.mjs";
import { buildProject } from "./dist/thickmarks.mjs";
const { inputs, outputs, parts: colors, ...settings } =
  JSON.parse(readFileSync(new URL("../cad/pullout.json", import.meta.url), "utf8"));
for (const [key, make] of Object.entries(plans)) {
  let index = 0;
  const plan = make();
  const archive = buildProject(plan, () => createHash("sha256").update(key + index++).digest("hex").slice(0, 32));
  const files = unzipSync(archive);
  const read = path => JSON.parse(strFromU8(files[path]));
  const [, sizes, parts] = read("manifest.json").documents;
  const meta = read("metadata/" + sizes.id + ".json");
  const rows = read("metadata/" + parts.id + ".json").rowIds;
  const fields = {}, objects = {};
  for (const [key, alias] of Object.entries(meta.aliases)) {
    const input = !plan.sheets[0].rows[Number(key.slice(1))-1][1].startsWith("=");
    fields[alias] = { sheet: sizes.id, cell: meta.identities[key], input };
  }
  for (const alias of [...inputs, ...outputs]) assert.ok(fields[alias], alias);
  const cutRows = { Left: "A2", Right: "A2", Front: "A3", Back: "A3", Bottom: "A4" };
  for (const name of Object.keys(colors))
    objects[name] = { sheet: parts.id, row: rows[cutRows[name]],
      color: colors[name] };
  files["inspection.json"] = strToU8(JSON.stringify({
    ...settings,
    fields, parts: objects, model: key === "QuarterJoint" ? "quarter" : "pullout",
  }));
  const data = zipSync(files, {mtime: new Date(2020, 0, 1)});
  const path = new URL("../examples/" + key + ".thickmarks", import.meta.url);
  if (process.argv.includes("--write")) writeFileSync(path, data);
  else assert.deepEqual(readFileSync(path), Buffer.from(data), key + " needs regeneration");
}
