import { zipSync } from "fflate";

export interface Sheet {
  name: string;
  formulas: boolean;
  rows: string[][];
  aliases?: Record<string, string>;
  view?: "cutlist" | "checklist";
}

export interface ProjectInput {
  version: 1;
  name: string;
  parameters?: Record<string, string>;
  scratchpads?: { name: string; text: string }[];
  sheets?: Sheet[];
}

const roles = {
  cutlist: ["label", "material", "length", "width", "thickness", "quantity", "completed"],
  checklist: ["label", "quantity", "completed", "notes"],
};

export const maxBytes = 256 * 1024;
const utf8 = new TextEncoder();

function check(ok: unknown, path: string, message: string): asserts ok {
  if (!ok) throw new Error(path + ": " + message);
}

function fields(value: unknown, path: string, allowed?: string[]) {
  check(value && typeof value === "object" && !Array.isArray(value), path, "expected an object");
  if (allowed)
    for (const key of Object.keys(value))
      check(allowed.includes(key), path + "." + key, "unsupported field");
}

function text(value: unknown, path: string, required = false) {
  check(
    typeof value === "string" && !/[\0\uD800-\uDFFF]/u.test(value),
    path,
    "expected Unicode text without NUL",
  );
  if (required) check(value.trim(), path, "cannot be blank");
}

function alias(value: string, path: string, names: Set<string>) {
  text(value, path, true);
  check(
    /^[A-Z][a-z][A-Za-z0-9]+$/.test(value) && !["FlOz", "Tbsp", "Tbs"].includes(value),
    path,
    "use a name like BoxWidth (three or more letters and digits, no units)",
  );
  check(!names.has(value), path, "duplicate alias " + value);
  names.add(value);
}

function validate(input: unknown): asserts input is ProjectInput {
  fields(input, "project", ["version", "name", "parameters", "scratchpads", "sheets"]);
  const p = input as ProjectInput;
  check(p.version === 1, "version", "expected 1");
  text(p.name, "name", true);
  const names = new Set<string>();
  function document(name: string, path: string) {
    text(name, path, true);
    check(!/[\r\n#]/.test(name) && !names.has(name), path, "use a unique single line without #");
    names.add(name);
  }
  if ("parameters" in p) {
    fields(p.parameters, "parameters");
    const entries = Object.entries(p.parameters!);
    check(entries.length >= 1 && entries.length <= 256, "parameters", "supply 1–256 parameters");
    const used = new Set<string>();
    for (const [key, value] of entries) {
      alias(key, "parameters." + key, used);
      text(value, "parameters." + key, true);
    }
    document("Parameters", "parameters");
  }
  if ("scratchpads" in p) {
    check(Array.isArray(p.scratchpads), "scratchpads", "expected an array");
    p.scratchpads.forEach((pad, i) => {
      const path = "scratchpads[" + i + "]";
      fields(pad, path, ["name", "text"]);
      document(pad.name, path + ".name");
      text(pad.text, path + ".text");
    });
  }
  if ("sheets" in p) {
    check(Array.isArray(p.sheets), "sheets", "expected an array");
    p.sheets.forEach((s, i) => {
      const path = "sheets[" + i + "]";
      fields(s, path, ["name", "formulas", "rows", "aliases", "view"]);
      document(s.name, path + ".name");
      check(typeof s.formulas === "boolean", path + ".formulas", "choose true or false");
      check(
        Array.isArray(s.rows) && s.rows.length && s.rows.length <= 2048,
        path + ".rows",
        "supply 1–2048 rows",
      );
      if ("view" in s) {
        check(
          s.view === "cutlist" || s.view === "checklist",
          path + ".view",
          "expected cutlist or checklist",
        );
        check(s.rows.length > 1, path + ".rows", "include a header and data");
      }
      s.rows.forEach((row, r) => {
        const key = path + ".rows[" + r + "]";
        check(Array.isArray(row) && row.length > 0 && row.length <= 26, key, "supply 1–26 cells");
        if (s.view)
          check(row.length === roles[s.view].length, key, "expected " + roles[s.view].join(", "));
        row.forEach((cell, c) => text(cell, key + "[" + c + "]"));
      });
      if ("aliases" in s) {
        fields(s.aliases, path + ".aliases");
        const used = new Set<string>();
        for (const [key, name] of Object.entries(s.aliases!)) {
          const field = path + ".aliases." + key;
          check(
            /^[A-Z][1-9]\d*$/.test(key) &&
              s.rows[Number(key.slice(1)) - 1]?.length > key.charCodeAt(0) - 65,
            field,
            "expected an existing address such as B2",
          );
          alias(name, field, used);
        }
      }
    });
  }
  check(names.size && names.size <= 64, "project", "supply 1–64 documents");
}

export function parseProject(json: string): ProjectInput {
  check(utf8.encode(json).length <= maxBytes, "project", "maximum size is 256 KiB");
  const input: unknown = JSON.parse(json);
  validate(input);
  return input;
}

function randomId() {
  return Array.from(crypto.getRandomValues(new Uint8Array(16)), (byte) =>
    byte.toString(16).padStart(2, "0"),
  ).join("");
}

function csv(rows: string[][]) {
  return rows
    .map((row) => row.map((value) => '"' + value.replaceAll('"', '""') + '"').join(","))
    .join("\n");
}

function metadata({ rows, aliases = {}, view }: Sheet, id: () => string) {
  const rowIds: Record<string, string> = {};
  const columnIds: Record<string, string> = {};
  const columns: Record<string, string> = {};
  if (view) {
    rows.forEach((_, i) => (rowIds["A" + (i + 1)] = id()));
    roles[view].forEach(
      (role, i) => (columns[role] = columnIds[String.fromCharCode(65 + i) + "1"] = id()),
    );
  }
  return {
    dialect: { separator: ",", quote: '"', newline: "\n", bom: false, terminated: false },
    identities: Object.fromEntries(Object.keys(aliases).map((key) => [key, id()])),
    aliases,
    formats: {},
    rowIds,
    columnIds,
    history: {},
    views: view
      ? [
          {
            name: view === "cutlist" ? "Workshop" : "Tasks",
            type: view,
            columns,
            header: true,
            order: [],
          },
        ]
      : [],
  };
}

export function buildProject(input: ProjectInput, id = randomId): Uint8Array {
  validate(input);
  check(utf8.encode(JSON.stringify(input)).length <= maxBytes, "project", "maximum size is 256 KiB");
  const files: Record<string, Uint8Array> = {};
  const documents = [];
  const sheets = [...(input.sheets ?? [])];
  if (input.parameters) {
    const entries = Object.entries(input.parameters);
    sheets.unshift({
      name: "Parameters",
      formulas: true,
      rows: [["Parameter", "Value"], ...entries],
      aliases: Object.fromEntries(entries.map(([name], i) => ["B" + (i + 2), name])),
    });
  }
  for (const pad of input.scratchpads ?? []) {
    const key = id();
    documents.push({ id: key, type: "scratchpad", name: pad.name, formulas: true });
    files["scratchpads/" + key + ".txt"] = utf8.encode(pad.text);
  }
  for (const sheet of sheets) {
    const key = id();
    documents.push({ id: key, type: "spreadsheet", name: sheet.name, formulas: sheet.formulas });
    files["spreadsheets/" + key + ".csv"] = utf8.encode(csv(sheet.rows));
    files["metadata/" + key + ".json"] = utf8.encode(JSON.stringify(metadata(sheet, id)));
  }
  files["manifest.json"] = utf8.encode(
    JSON.stringify({
      format: "ThickMarks",
      version: 1,
      id: id(),
      name: input.name,
      defaults: { unit: "", divisions: 16, rounding: 0 },
      documents,
    }),
  );
  return zipSync(files, { mtime: new Date(2020, 0, 1) });
}
