import { execFileSync } from "node:child_process";
import { build } from "esbuild";
import { copyFileSync, readFileSync, writeFileSync } from "node:fs";
import { zipSync } from "fflate";
import { factories } from "./examples/projects.mjs";

const license = readFileSync("node_modules/fflate/LICENSE", "utf8");
await build({
  entryPoints: ["thickmarks.mts"],
  bundle: true,
  platform: "browser",
  format: "esm",
  target: "es2022",
  outfile: "dist/thickmarks.mjs",
  minify: true,
  banner: {
    js: "/*! ThickMarks (MIT), Copyright (c) 2026 Vincent La\nBundled fflate\n" + license + "*/",
  },
});

const files = {};
const revision = execFileSync("git", ["rev-parse", "HEAD"], { encoding: "utf8" }).trim();
writeFileSync(
  "dist/README.md",
  readFileSync("README.md", "utf8").replaceAll("/blob/master/", "/blob/" + revision + "/"),
);
for (const source of ["../LICENSE", "examples/generate.mjs", "examples/projects.mjs"]) {
  copyFileSync(source, "dist/" + source.split("/").at(-1));
}
for (const [slug, make] of Object.entries(factories)) {
  writeFileSync("dist/" + slug + ".json", JSON.stringify(make(), null, 2) + "\n");
}
for (const file of [
  "README.md",
  "LICENSE",
  "generate.mjs",
  "projects.mjs",
  "thickmarks.mjs",
  "thickmarks.d.mts",
  ...Object.keys(factories).map((key) => key + ".json"),
]) {
  files[file] = readFileSync("dist/" + file);
}
writeFileSync("dist/authoring.zip", zipSync(files));
