import { build } from "esbuild";
import fs from "node:fs";
import path from "node:path";

const pkg = "node_modules/@excalidraw/excalidraw/dist/prod";
const bundle = await build({
  conditions: ["production"],
  entryPoints: ["bootstrap.ts"],
  bundle: true,
  outdir: "dist",
  format: "esm",
  splitting: true,
  minify: true,
  target: "chrome122",
  legalComments: "external",
  metafile: true,
  define: { "process.env.NODE_ENV": '"production"' },
  loader: { ".woff2": "file", ".woff": "file", ".ttf": "file", ".svg": "file" },
});
fs.cpSync(pkg + "/fonts", "dist/fonts", { recursive: true });
const workerFiles = fs.readdirSync(pkg).filter((f) => f.endsWith(".js") && f !== "index.js");
for (const file of workerFiles) fs.copyFileSync(pkg + "/" + file, "dist/" + file);
fs.copyFileSync("index.html", "dist/index.html");
const notices = new Set();
for (const file of Object.keys(bundle.metafile.inputs)) {
  let dir = path.dirname(file);
  while (dir.startsWith("node_modules")) {
    if (fs.existsSync(dir + "/package.json")) {
      const { name, version, license } = JSON.parse(fs.readFileSync(dir + "/package.json", "utf8"));
      if (name) {
        const files = fs
          .readdirSync(dir)
          .filter(
            (f) => /^(licen[sc]e|notice|copying)(\.|$)/i.test(f) && fs.statSync(dir + "/" + f).isFile(),
          );
        notices.add(
          [
            name + " " + version + " " + license,
            ...files.map((f) => fs.readFileSync(dir + "/" + f, "utf8")),
          ].join("\n"),
        );
        break;
      }
    }
    dir = path.dirname(dir);
  }
}
// Use only this build's outputs. Earlier hashed chunks can coexist in an incremental build.
const assets = [
  "index.html",
  ...workerFiles,
  ...Object.keys(bundle.metafile.outputs).map((file) => path.relative("dist", file)),
  ...fs.readdirSync(pkg + "/fonts", { recursive: true }).map((file) => "fonts/" + file),
].sort();
for (const file of assets.filter((f) => f.endsWith(".LEGAL.txt")))
  notices.add(fs.readFileSync("dist/" + file, "utf8"));
fs.writeFileSync("dist/ThirdParty.txt", [...notices].sort().join("\n\n"));
const entries = assets
  .filter((f) => /\.(html|js|css|woff2?|ttf|svg)$/.test(f))
  .map((f) => "<file>" + f.replaceAll("\\", "/") + "</file>");
fs.writeFileSync(
  "dist/sketch.qrc",
  '<RCC><qresource prefix="/sketch">' + entries.join("\n") + "</qresource></RCC>",
);
