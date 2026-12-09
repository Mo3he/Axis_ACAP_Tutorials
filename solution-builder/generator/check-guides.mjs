#!/usr/bin/env node
// Check that the guide fragments only name code that exists: functions
// (`App::drain()`, `analyze()`), settings (`Color_Tolerance`) and the
// numbered sections of app.cpp ("section 2, "Start and stop""). A guide that
// talks about code the reader can't find is worse than no guide.
//
//   node generator/check-guides.mjs        exit status 1 on a problem
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

import { loadCatalogue } from "./catalogue.mjs";

const root = join(dirname(fileURLToPath(import.meta.url)), "..");
const catalogue = loadCatalogue(root);
const rt = catalogue.runtime;
const runtimeCode = Object.values(rt.files).join("\n");
// Library and language names the guides mention but this code doesn't define.
const EXTERNAL = /^(g_|ax_|axo_|vdo_|cv::|std::|cairo|MQTTAsync|openlog|syslog|main$)/;
const problems = [];

function check(where, guide, code, params) {
  for (const [, ticked] of guide.matchAll(/`([^`\n]+)`/g)) {
    // A function: name() or Class::name() or Class::name
    const fn = ticked.match(/^(?:([A-Z]\w*)::)?(~?\w+)\(\)$/) || ticked.match(/^([A-Z]\w*)::(\w+)$/);
    if (fn) {
      const [, cls, name] = fn;
      if (EXTERNAL.test(name) || (cls && EXTERNAL.test(cls + "::"))) continue;
      const found = cls ? new RegExp(`\\b${cls}::${name}\\(|\\b${name}\\(`).test(code) && code.includes(cls) : new RegExp(`\\b${name}\\(`).test(code);
      if (!found) problems.push(`${where}: \`${ticked}\` isn't in the code`);
      continue;
    }
    // A setting: Prefix_Name
    if (/^[A-Z][a-z]+_[A-Z]\w+$/.test(ticked) && !params.includes(ticked)) {
      problems.push(`${where}: setting \`${ticked}\` isn't declared`);
    }
  }
  // "section N, "Title"" must match a "// --- N. Title" heading in app.cpp.
  for (const [, n, title] of guide.matchAll(/[Ss]ection (\d), "([^"]+)"/g)) {
    if (!rt.files["app.cpp"].includes(`// --- ${n}. ${title} `)) problems.push(`${where}: app.cpp has no section ${n}, "${title}"`);
  }
}

// A part's settings, with its route setting (route.param).
const names = (c) => [...c.json.params.map((p) => p.name), ...(c.json.route ? [c.json.route.param] : [])];
const allParams = ["Video_Camera", ...Object.values(catalogue.components).flatMap(names)];
check("runtime/guide.md", rt.guide, runtimeCode, allParams);
for (const [id, c] of Object.entries(catalogue.components)) {
  const code = runtimeCode + "\n" + Object.values(c.files).join("\n");
  check(`components/${id}/guide.md`, c.guide, code, ["Video_Camera", ...names(c), ...(c.json.requires ?? []).flatMap((r) => names(catalogue.components[r]))]);
}
if (problems.length) {
  console.error(problems.join("\n"));
  process.exit(1);
}
console.log(`guides ok: runtime and ${Object.keys(catalogue.components).length} components`);
