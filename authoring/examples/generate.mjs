import { readFileSync, writeFileSync } from "node:fs";
import { buildProject, parseProject } from "./thickmarks.mjs";
import { factories } from "./projects.mjs";

const [source, output] = process.argv.slice(2);
if (!output)
  throw new Error("Usage: node generate.mjs cigar-box|drawer-cabinet|input.json output.thickmarks");
const input = Object.hasOwn(factories, source)
  ? factories[source]()
  : parseProject(readFileSync(source, "utf8"));
writeFileSync(output, buildProject(input), { flag: "wx" });
