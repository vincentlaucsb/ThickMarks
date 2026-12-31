import { copyFileSync, mkdirSync, writeFileSync } from "node:fs";
import { execFileSync } from "node:child_process";
import { plans } from "../../authoring/examples/drawer.mjs";
import { factories } from "../../authoring/dist/projects.mjs";
import { buildProject } from "../../authoring/dist/thickmarks.mjs";

const repo = "vincentlaucsb/ThickMarks";
const revision = execFileSync("git", ["rev-parse", "HEAD"], { encoding: "utf8" }).trim();
const api = "https://api.github.com/repos/" + repo;

// Check anonymously. Release availability must never depend on a runner's token.
async function releaseAvailable() {
  try {
    const response = await fetch(api + "/releases/latest", { signal: AbortSignal.timeout(10000) });
    if (!response.ok) return false;
    const release = await response.json();
    if (release.draft || release.prerelease) return false;
    const platforms = ["Windows-x86_64.zip", "Linux-x86_64.tar.gz", "macOS-arm64.zip"];
    const accessible = await Promise.all(
      platforms.map(async (suffix) => {
        const asset = release.assets.find((a) => a.state === "uploaded" && a.name.endsWith(suffix));
        if (!asset) return false;
        return (
          await fetch(asset.browser_download_url, {
            method: "HEAD",
            signal: AbortSignal.timeout(15000),
          })
        ).ok;
      }),
    );
    return accessible.every(Boolean);
  } catch {
    return false;
  }
}

const available = await releaseAvailable();
if (!available) console.warn("Public download unavailable. Linking to release history.");
mkdirSync("generated", { recursive: true });
writeFileSync("generated/repository.json", JSON.stringify({ repo, revision, available }));

// Only reviewed assets go into the publish tree.
mkdirSync("public/downloads", { recursive: true });
copyFileSync("../app/resources/mark.svg", "public/mark.svg");
for (const name of Object.keys(plans))
  copyFileSync("../examples/" + name + ".thickmarks", "public/downloads/" + name + ".thickmarks");
for (const shot of ["drawer-add.png", "drawer-subtract.png"])
  copyFileSync("../docs/screens/" + shot, "public/" + shot);
copyFileSync("../docs/screens/cuts.png", "public/cuts.png");
copyFileSync("../docs/desktop.png", "public/desktop.png");
for (const name of ["archivo", "manrope"]) {
  const font = "node_modules/@fontsource-variable/" + name;
  copyFileSync(font + "/files/" + name + "-latin-wght-normal.woff2", "public/" + name + ".woff2");
  copyFileSync(font + "/LICENSE", "public/" + name + "-license.txt");
}
for (const file of [
  "README.md",
  "LICENSE",
  "thickmarks.mjs",
  "thickmarks.d.mts",
  "projects.mjs",
  "generate.mjs",
  "authoring.zip",
]) {
  copyFileSync("../authoring/dist/" + file, "public/downloads/" + file);
}
for (const [slug, make] of Object.entries(factories)) {
  copyFileSync("../authoring/dist/" + slug + ".json", "public/downloads/" + slug + ".json");
  writeFileSync("public/downloads/" + slug + ".thickmarks", buildProject(make()));
}
copyFileSync("src/save.mjs", "public/save.mjs");
