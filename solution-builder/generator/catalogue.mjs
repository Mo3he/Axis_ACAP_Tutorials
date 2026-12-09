// Reads the runtime, the dependency fragments and every component from disk
// into the catalogue generate() takes. The site build writes the same object
// as JSON for the builder page.
import { readFileSync, readdirSync, existsSync } from "node:fs";
import { join } from "node:path";

function readText(path) {
  return readFileSync(path, "utf8");
}

function readJson(path) {
  return JSON.parse(readText(path));
}

export function loadCatalogue(root) {
  const runtimeDir = join(root, "runtime");
  const rt = readJson(join(runtimeDir, "runtime.json"));
  const runtime = { json: rt, guide: readText(join(runtimeDir, "guide.md")), files: {} };
  for (const f of [...rt.files, ...rt.pipelineFiles, "LICENSE", "build.sh"]) runtime.files[f] = readText(join(runtimeDir, f));

  const depsDir = join(root, "deps");
  const deps = { cmake: readText(join(depsDir, "cmake.dockerfile.part")).trimEnd() };
  for (const [id, json] of Object.entries(readJson(join(depsDir, "deps.json")))) {
    deps[id] = {
      json,
      dockerfile: readText(join(depsDir, json.dockerfile)).trimEnd(),
      license: readText(join(depsDir, json.license)),
    };
  }

  const components = {};
  const compDir = join(root, "components");
  for (const id of readdirSync(compDir).sort()) {
    const dir = join(compDir, id);
    if (!existsSync(join(dir, "component.json"))) continue;
    const json = readJson(join(dir, "component.json"));
    if (json.id !== id) throw new Error(`${dir}: component.json has id "${json.id}"`);
    const files = {};
    for (const f of json.files) files[f] = readText(join(dir, f));
    const optional = (f) => (existsSync(join(dir, f)) ? readText(join(dir, f)) : undefined);
    components[id] = {
      json,
      guide: readText(join(dir, "guide.md")),
      files,
      template: json.template ? readText(join(dir, json.template)) : undefined,
      // A section of its own on the settings page, instead of plain fields.
      settingsHtml: optional("settings.html"),
      settingsJs: optional("settings.js"),
      // Build steps of its own, such as downloading a model, and their notice.
      dockerfile: json.dockerfile ? readText(join(dir, json.dockerfile)).trimEnd() : undefined,
      license: json.license ? readText(join(dir, json.license)) : undefined,
    };
  }
  // A file several components share (such as overlay_service.h) must be the
  // same in each: an app gets only one copy.
  const seen = {};
  for (const [id, c] of Object.entries(components)) {
    for (const [f, text] of Object.entries(c.files)) {
      if (seen[f] && seen[f].text !== text) throw new Error(`components ${seen[f].id} and ${id} have different copies of ${f}`);
      seen[f] ??= { id, text };
    }
  }
  // Ready-made selections, shown as ideas on the builder page.
  const recipes = [];
  const recipeDir = join(root, "recipes");
  if (existsSync(recipeDir)) {
    for (const f of readdirSync(recipeDir).filter((f) => f.endsWith(".json")).sort()) recipes.push(readJson(join(recipeDir, f)));
  }
  // Camera models for the picker: chip, video, I/O ports.
  const cameraFile = join(root, "cameras.json");
  const cameras = existsSync(cameraFile) ? readJson(cameraFile).cameras : [];
  return { version: 1, runtime, deps, components, recipes, cameras };
}
