#!/usr/bin/env node
// Snapshot test of the generator: for every recipe, the files the generator
// writes itself (main.cpp, Makefile, manifest, Dockerfile, settings page) and
// the guide's outline, compared with generator/snapshots/<recipe>/.
//
//   node generator/snapshots.mjs            compare; exit 1 on a difference
//   node generator/snapshots.mjs --update   write the snapshots again
//
// Takes a second, where building every step takes many minutes: a generator
// change shows up here first, and as a readable diff in review. Component and
// runtime sources are copied unchanged, so they aren't part of the snapshots.
import { existsSync, mkdirSync, readFileSync, readdirSync, rmSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

import { loadCatalogue } from "./catalogue.mjs";
import { generate } from "./generate.mjs";

const root = join(dirname(fileURLToPath(import.meta.url)), "..");
const dir = join(root, "generator", "snapshots");
const update = process.argv.includes("--update");
const GENERATED = ["Dockerfile", "app/manifest.json", "app/Makefile", "app/main.cpp", "app/html/index.html"];

const catalogue = loadCatalogue(root);
const recipes = readdirSync(join(root, "recipes")).filter((f) => f.endsWith(".json")).sort();
let failed = 0;
if (update) rmSync(dir, { recursive: true, force: true });

for (const file of recipes) {
  const name = file.replace(/\.json$/, "");
  const result = generate(catalogue, JSON.parse(readFileSync(join(root, "recipes", file), "utf8")));
  if (!result.ok) {
    console.error(`FAIL ${name}: ${result.problems.join(" ")}`);
    failed++;
    continue;
  }
  const files = {};
  for (const f of GENERATED) if (result.project[f] !== undefined) files[f] = result.project[f];
  files["guide-outline.md"] = result.guide.split("\n").filter((l) => /^#{1,3} /.test(l)).join("\n") + "\n";

  for (const [f, text] of Object.entries(files)) {
    const path = join(dir, name, f);
    if (update) {
      mkdirSync(dirname(path), { recursive: true });
      writeFileSync(path, text);
    } else if (!existsSync(path) || readFileSync(path, "utf8") !== text) {
      console.error(`DIFF ${name}/${f}`);
      failed++;
    }
  }
}

if (update) console.log(`snapshots written: ${recipes.length} recipes`);
else if (failed) {
  console.error(`${failed} difference(s). If the change is intended: node generator/snapshots.mjs --update, and commit the snapshots.`);
  process.exit(1);
} else console.log(`snapshots ok: ${recipes.length} recipes`);
