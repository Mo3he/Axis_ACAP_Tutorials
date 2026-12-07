#!/usr/bin/env node
// Write a solution's steps and guide to a folder.
//
//   node generator/cli.mjs <recipe.json> <out-dir>
//
// <out-dir>/<appName>-step-1 ... -step-N are complete projects (build each
// with ./build.sh; the folder name also names the build image);
// <out-dir>/GUIDE.md is the lesson.
import { mkdirSync, readFileSync, rmSync, writeFileSync, chmodSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

import { loadCatalogue } from "./catalogue.mjs";
import { generate } from "./generate.mjs";

const root = join(dirname(fileURLToPath(import.meta.url)), "..");
const [recipePath, out] = process.argv.slice(2);
if (!recipePath || !out) {
  console.error("usage: cli.mjs <recipe.json> <out-dir>");
  process.exit(2);
}
const recipe = JSON.parse(readFileSync(recipePath, "utf8"));
const result = generate(loadCatalogue(root), recipe);
if (!result.ok) {
  for (const p of result.problems) console.error("problem:", p);
  process.exit(1);
}
rmSync(out, { recursive: true, force: true });
for (const step of result.steps) {
  const dir = join(out, `${recipe.appName}-step-${step.n}`);
  for (const [path, text] of Object.entries(step.files)) {
    mkdirSync(dirname(join(dir, path)), { recursive: true });
    writeFileSync(join(dir, path), text);
  }
  chmodSync(join(dir, "build.sh"), 0o755);
  console.log(`step ${step.n}: ${step.title} (${Object.keys(step.diff).length} file(s) new or changed)`);
}
writeFileSync(join(out, "GUIDE.md"), result.guide);
console.log(`guide: ${join(out, "GUIDE.md")}`);
