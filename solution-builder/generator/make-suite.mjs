#!/usr/bin/env node
// Write the device-test suite for a recipe, for tools/devtest (the harness on
// the build host), from the test fragments of the runtime and components:
//
//   runtime/devtest.py                     every app
//   components/<id>/devtest.py             when <id> is in the recipe
//   components/<id>/devtest+<other>.py     when both are in the recipe
//   components/<id>/conftest.py            extra fixtures (e.g. the MQTT broker)
//
//   node generator/make-suite.mjs <recipe.json> <suites-dir>
// writes <suites-dir>/<appName>/{conftest.py, test_<appName>.py, claims.json}.
import { existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

import { loadCatalogue } from "./catalogue.mjs";
import { resolve, signalsOf } from "./generate.mjs";

const root = join(dirname(fileURLToPath(import.meta.url)), "..");
const [recipePath, suitesDir] = process.argv.slice(2);
if (!recipePath || !suitesDir) {
  console.error("usage: make-suite.mjs <recipe.json> <suites-dir>");
  process.exit(2);
}
const recipe = JSON.parse(readFileSync(recipePath, "utf8"));
const { ordered, problems } = resolve(loadCatalogue(root), recipe);
if (problems.length) {
  console.error(problems.join("\n"));
  process.exit(1);
}
const ids = ordered.map((c) => c.json.id);
const app = recipe.appName;
const read = (...p) => readFileSync(join(root, ...p), "utf8");
// Log lines that say a part is ready, such as "Model loaded": the stop test
// waits for them, since an app can't stop in the middle of loading a model.
const ready = ordered.map((c) => c.json.readyLog).filter(Boolean);
// Whether any part reports readings (numbers or text), not only states.
const readings = ordered.some((c) => (c.json.produces?.observations ?? []).length);
// The results the app reports, for the route tests: [["color/match", "states"], ...].
const signals = signalsOf(ordered).map((sig) => [sig.ref, sig.kind]);
const fill = (text) =>
  text.replaceAll("{{APP}}", app).replaceAll("{{READY}}", JSON.stringify(ready)).replaceAll("{{READINGS}}", readings ? "True" : "False").replaceAll("{{SIGNALS}}", JSON.stringify(signals));

let conftest = read("devtest", "conftest.py");
const parts = [read("runtime", "devtest.py")];
for (const id of ids) {
  const dir = join(root, "components", id);
  if (existsSync(join(dir, "conftest.py"))) conftest += readFileSync(join(dir, "conftest.py"), "utf8");
  if (existsSync(join(dir, "devtest.py"))) parts.push(readFileSync(join(dir, "devtest.py"), "utf8"));
  for (const other of ids) {
    const pair = join(dir, `devtest+${other}.py`);
    if (existsSync(pair)) parts.push(readFileSync(pair, "utf8"));
  }
}

const claims = [];
for (const part of parts) {
  for (const m of part.matchAll(/^# claim ([A-Z0-9-]+): (.+)$/gm)) {
    if (!claims.some((c) => c.tests[0] === m[1])) claims.push({ id: m[1].toLowerCase(), claim: m[2], tests: [m[1]] });
  }
}
const header = `"""Solution builder recipe ${app} (${recipe.title}): ${ids.join(", ")}.
Assembled by solution-builder/generator/make-suite.mjs from the components'
test fragments; edit those, not this file."""
`;
const test = header + fill(read("devtest", "common.py")) + parts.map((p) => "\n\n" + p.trim() + "\n").join("");

const out = join(suitesDir, app);
mkdirSync(out, { recursive: true });
writeFileSync(join(out, "conftest.py"), fill(conftest));
writeFileSync(join(out, `test_${app}.py`), test);
writeFileSync(join(out, "claims.json"), JSON.stringify({
  app: recipe.title,
  source: `Axis_ACAP_Tutorials/solution-builder/${recipePath.replace(/^.*recipes\//, "recipes/")}`,
  claims,
}, null, 1) + "\n");
console.log(`${out}: ${claims.length} claims, ${parts.length} fragment(s)`);
