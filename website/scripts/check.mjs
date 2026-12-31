import { plans } from "../../authoring/examples/drawer.mjs";
import assert from "node:assert/strict";
import { execFileSync, spawnSync } from "node:child_process";
import { mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync } from "node:fs";
import { createServer } from "node:http";
import { tmpdir } from "node:os";
import { extname, resolve } from "node:path";
import { chromium } from "playwright";
import { AxeBuilder } from "@axe-core/playwright";

const base = "/thickmarks/";
const routes = ["", "examples/", "ai/", "create/"];
const examples = { "cigar-box": 10, "drawer-cabinet": 24 };
const downloads = [
  "LICENSE",
  "README.md",
  "authoring.zip",
  "thickmarks.mjs",
  "thickmarks.d.mts",
  "generate.mjs",
  "projects.mjs",
  ...Object.keys(examples).flatMap((key) => [key + ".thickmarks", key + ".json"]),
];
const files = new Set([
  ...routes.map((path) => path + "index.html"),
  ...downloads.map((path) => "downloads/" + path),
  "desktop.png",
  "cuts.png",
  "drawer-add.png",
  "drawer-subtract.png",
  ...Object.keys(plans).map(name => "downloads/" + name + ".thickmarks"),
  "mark.svg",
  "save.mjs",
  "archivo.woff2",
  "manrope.woff2",
  "archivo-license.txt",
  "manrope-license.txt",
]);
for (const entry of readdirSync("dist", { recursive: true, withFileTypes: true })) {
  const file = resolve(entry.parentPath, entry.name)
    .slice(resolve("dist").length + 1)
    .replaceAll("\\", "/");
  if (entry.isDirectory()) continue;
  assert(entry.isFile(), file);
  if (/^_astro\/Layout\.[\w-]+\.css$/.test(file)) files.add(file);
  assert(files.has(file), "Unexpected public file: " + file);
}
for (const file of files) readFileSync("dist/" + file);

for (const name of Object.keys(plans))
  assert.deepEqual(readFileSync("dist/downloads/" + name + ".thickmarks"),
                   readFileSync("../examples/" + name + ".thickmarks"));

const native = resolve(
  "../build/core/thickmarks_authoring" + (process.platform === "win32" ? ".exe" : ""),
);
function verify(file, slug, width) {
  execFileSync(native, [file, slug, String(width)], { stdio: "inherit" });
}
function offline(dir) {
  if (process.platform !== "win32")
    execFileSync("unzip", ["-q", "dist/downloads/authoring.zip", "-d", dir]);
  else execFileSync("tar", ["-xf", resolve("dist/downloads/authoring.zip"), "-C", dir]);
  assert.deepEqual(
    readdirSync(dir).sort(),
    downloads.filter((file) => !/\.(thickmarks|zip)$/.test(file)).sort(),
  );
  for (const file of readdirSync(dir))
    assert.deepEqual(readFileSync(dir + "/" + file), readFileSync("dist/downloads/" + file));
  for (const [slug, width] of Object.entries(examples)) {
    const original = "dist/downloads/" + slug + ".thickmarks";
    verify(original, slug, width);
    for (const source of [slug, slug + ".json"]) {
      const out = source + ".thickmarks";
      execFileSync(process.execPath, ["generate.mjs", source, out], { cwd: dir });
      verify(dir + "/" + out, slug, width);
    }
    const corrupt = dir + "/broken.thickmarks";
    writeFileSync(corrupt, readFileSync(original).subarray(0, 120));
    assert.equal(spawnSync(native, [corrupt, slug, String(width)]).status, 1);
  }
}

const types = {
  ".html": "text/html; charset=utf-8",
  ".mjs": "text/javascript",
  ".css": "text/css",
  ".svg": "image/svg+xml",
  ".png": "image/png",
  ".woff2": "font/woff2",
};
const server = createServer((req, res) => {
  const path = new URL(req.url, "http://localhost").pathname;
  const file = path.slice(base.length) + (path.endsWith("/") ? "index.html" : "");
  if (!path.startsWith(base) || !files.has(file)) return res.writeHead(404).end();
  res.setHeader("Content-Type", types[extname(file)] ?? "application/octet-stream");
  res.end(readFileSync("dist/" + file));
});

async function browserTests(browser, dir) {
  const origin = "http://127.0.0.1:" + server.address().port;
  const url = origin + base;
  assert.equal((await fetch(origin)).status, 404);
  assert.equal((await fetch(url + "unknown/")).status, 404);
  mkdirSync("previews", { recursive: true });
  const context = await browser.newContext();
  const page = await context.newPage();
  page.setDefaultTimeout(5000);
  const errors = [];
  page.on("pageerror", (e) => errors.push(e.message));
  page.on("console", (msg) => {
    if (msg.type() === "error") errors.push(msg.text());
  });
  page.on("response", (r) => {
    if (!r.ok()) errors.push(r.url());
  });
  await context.route("**/*", (route) => {
    const request = route.request();
    if (request.method() === "GET" && request.url().startsWith(url)) return route.continue();
    errors.push(request.url());
    return route.abort();
  });
  for (const route of routes) {
    await page.goto(url + route);
    assert.equal(
      await page.locator("link[rel=canonical]").getAttribute("href"),
      "https://vincela.com" + base + route,
    );
    await page.evaluate(() => document.fonts.ready);
    for (const width of [1440, 390, 320, 920]) {
      await page.setViewportSize({ width, height: 900 });
      assert(
        await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth),
        route + " overflow at " + width,
      );
      if (width === 1440 || width === 390) {
        await page.screenshot({
          path: "previews/" + (route.slice(0, -1) || "home") + "-" + width + ".png",
          fullPage: true,
        });
        const audit = await new AxeBuilder({ page })
          .withTags(["wcag2a", "wcag2aa", "wcag21a", "wcag21aa"])
          .analyze();
        for (const issue of audit.violations)
          errors.push([route, width, issue.id, issue.nodes.map((n) => n.target)]);
      }
    }
    for (const link of await page.locator("a").evaluateAll((nodes) => nodes.map((n) => n.href))) {
      if (link.startsWith(origin)) {
        assert(link.startsWith(url), link);
        assert.equal((await fetch(link)).status, 200, link);
      } else assert(link.startsWith("https://github.com/vincentlaucsb/ThickMarks"), link);
    }
    await page.keyboard.press("Tab");
    assert(await page.locator(".skip:focus").count());
    await page.keyboard.press("Enter");
    assert.equal(new URL(page.url()).hash, "#main");
  }
  async function download(selector, slug, width) {
    const event = page.waitForEvent("download");
    await page.locator(selector).click();
    const file = await event;
    assert.equal(file.suggestedFilename(), slug + ".thickmarks");
    await file.saveAs(dir + "/download.thickmarks");
    verify(dir + "/download.thickmarks", slug, width);
  }
  await page.goto(url);
  await page.keyboard.press("Tab");
  await page.keyboard.press("Tab");
  await page.keyboard.press("Tab");
  assert(await page.locator("nav a:focus").count());
  await page.keyboard.press("Enter");
  await page.waitForURL(url + "examples/");
  await page.locator("#drawer-cabinet input[name=Drawers]").fill("0");
  assert(await page.locator("#drawer-cabinet .custom").isDisabled());
  await page.locator("#drawer-cabinet input[name=Drawers]").fill("3");
  for (const [slug, width] of Object.entries(examples)) {
    const card = "#" + slug;
    await page.locator(card + " input[name=Width]").fill(String(width + 4));
    assert((await page.locator(card + " output").textContent()).startsWith(String(width + 4)));
    await download(card + " .custom", slug, width + 4);
    await page.locator(card + " .prompt button").click();
    assert((await page.locator(card + " details p").textContent()).includes(width + 4 + " in"));
    assert((await page.locator(card + " details p").textContent()).includes(slug + ".json"));
  }
  await page.goto(url + "ai/");
  await page.evaluate(() => {
    navigator.clipboard.writeText = async () => {
      throw new Error("Denied");
    };
  });
  await page.locator(".prompt button").click();
  await page.locator("details p").waitFor();
  await page.reload();
  await context.grantPermissions(["clipboard-write", "clipboard-read"]);
  await page.locator(".prompt button").click();
  await page.getByText("Copied", { exact: true }).waitFor();
  assert((await page.evaluate(() => navigator.clipboard.readText())).includes("version 1 JSON"));
  await page.goto(url + "create/");
  const input = page.locator("#input");
  await input.fill("{");
  assert(await page.locator("#save").isDisabled());
  await input.fill('{"version":1,"name":"a","sheets":[{}]}');
  assert.match(await page.locator("#summary").textContent(), /sheets\[0\].name/);
  await input.fill('{"version":1,"name":"<img src=x>","parameters":{"Width":"3 in"}}');
  assert.equal(await page.locator("#summary img").count(), 0);
  await page.locator("#sample").click();
  await download("#save", "cigar-box", 10);
  const upload = page.locator("input[type=file]");
  await upload.setInputFiles({
    name: "big.json",
    mimeType: "application/json",
    buffer: Buffer.alloc(262145),
  });
  assert(await page.locator("#save").isDisabled());
  await upload.setInputFiles("dist/downloads/drawer-cabinet.json");
  await download("#save", "drawer-cabinet", 24);
  const project = JSON.parse(await input.inputValue());
  project.parameters.Width = "31 in";
  await input.fill(JSON.stringify(project));
  await download("#save", "drawer-cabinet", 31);
  assert.deepEqual(errors, []);
}

const dir = mkdtempSync(tmpdir() + "/thickmarks-");
try {
  offline(dir);
  await new Promise((resolve) => server.listen(0, "127.0.0.1", resolve));
  const browser = await chromium.launch();
  try {
    await browserTests(browser, dir);
  } finally {
    await browser.close();
  }
  console.log("Public output, offline kit, browser and native checks passed");
} finally {
  server.close();
  rmSync(dir, { recursive: true, force: true });
}
