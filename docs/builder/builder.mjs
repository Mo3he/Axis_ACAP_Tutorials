// The solution builder page: pick components, read the step-by-step guide to
// build the app yourself, and download each step's files or the finished
// reference solution.
//
// Everything happens in the browser, with the same generator the site's
// build and CI use (generate.mjs) and the catalogue made by the site build.
import { generate } from "./generate.mjs?v=101c376d88";
import { Marked } from "./marked.esm.js?v=bf0068ef0c";
import { zip } from "./zip.mjs?v=91b58c1451";

const root = document.getElementById("builder");
const catalogue = await (await fetch(root.dataset.catalogue)).json();
const components = Object.values(catalogue.components).map((c) => c.json);

const SOCS = { "": "Any camera", artpec7: "ARTPEC-7", artpec8: "ARTPEC-8", artpec9: "ARTPEC-9", cv25: "CV25 (Ambarella)", cv75: "CV75 (Ambarella)" };
const GROUPS = [
  { title: "What it looks at or measures", roles: ["analyzer", "source"] },
  { title: "Where the results go", roles: ["sink"] },
  { title: "Extras", roles: ["page"] },
];

const esc = (s) => String(s).replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" })[c]);
// "Text panel" -> "text panel", but "MQTT" stays "MQTT".
const lowerFirst = (t) => (/^[A-Z][a-z]/.test(t) ? t[0].toLowerCase() + t.slice(1) : t);
const slug = (t) => t.toLowerCase().replace(/<[^>]+>/g, "").replace(/&[a-z]+;|&#\d+;/g, "").replace(/[^a-z0-9]+/g, "-").replace(/^-|-$/g, "");

// --- The selection, kept in the address so it can be shared -----------------------

function readHash() {
  const p = new URLSearchParams(location.hash.slice(1));
  return {
    components: (p.get("c") || "").split(",").filter((id) => catalogue.components[id]),
    soc: SOCS[p.get("soc")] ? p.get("soc") : "",
    appName: /^[a-z][a-z0-9_]{0,30}$/.test(p.get("name") || "") ? p.get("name") : "",
  };
}

function stateQuery(state) {
  const p = new URLSearchParams();
  if (state.components.length) p.set("c", state.components.join(","));
  if (state.soc) p.set("soc", state.soc);
  if (state.appName) p.set("name", state.appName);
  p.set("v", catalogue.version);
  return p.toString();
}

function writeHash(state) {
  history.replaceState(null, "", "#" + stateQuery(state));
}

// The section a shared link points at (#...&s=step-2-add-color-check).
const wantedSection = new URLSearchParams(location.hash.slice(1)).get("s");

let state = readHash();

// --- The guide as HTML ------------------------------------------------------------------

const marked = new Marked({ gfm: true });
marked.use({
  renderer: {
    heading({ tokens, depth }) {
      const text = this.parser.parseInline(tokens);
      if (depth === 1) return "";
      const id = slug(text);
      return `<h${depth} id="${id}"><a class="anchor" href="#${id}" aria-hidden="true">#</a>${text}</h${depth}>\n`;
    },
    link({ href, tokens }) {
      const external = /^https?:/.test(href) && !href.startsWith("https://axis.mohome.net");
      return `<a href="${esc(href)}"${external ? ' target="_blank" rel="noopener"' : ""}>${this.parser.parseInline(tokens)}</a>`;
    },
    blockquote({ tokens }) {
      const body = this.parser.parse(tokens);
      const alert = body.match(/^<p>\[!(NOTE|TIP|WARNING|IMPORTANT)\]\s*/);
      if (!alert) return `<blockquote>${body}</blockquote>\n`;
      const kind = alert[1].toLowerCase();
      const title = { note: "Note", tip: "Tip", warning: "Warning", important: "Important" }[kind];
      return `<div class="callout ${kind}"><strong>${title}</strong>${body.replace(alert[0], "<p>")}</div>\n`;
    },
    code({ text, lang }) {
      const label = lang ? `<span class="lang">${esc(lang)}</span>` : "";
      let body = esc(text);
      if (lang === "diff") {
        body = text.split("\n").map((line) => {
          const kind = line[0] === "+" ? "add" : line[0] === "-" ? "del" : "same";
          return `<span class="${kind}">${esc(line)}</span>`;
        }).join("\n");
      }
      return `<div class="code">${label}<button type="button" class="copy" aria-label="Copy code">Copy</button><pre><code>${body}</code></pre></div>\n`;
    },
  },
});

// --- Downloads ------------------------------------------------------------------------------

function download(name, files) {
  const blob = new Blob([zip(files)], { type: "application/zip" });
  const a = document.createElement("a");
  a.href = URL.createObjectURL(blob);
  a.download = name;
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 10000);
}

function filesOf(prefix, files) {
  return Object.entries(files).map(([path, text]) => ({ path: `${prefix}/${path}`, text, executable: path === "build.sh" }));
}

// --- Drawing the page ----------------------------------------------------------------------

function picker() {
  const groups = GROUPS.map((g) => {
    const items = components
      .filter((c) => g.roles.includes(c.role))
      .map((c) => {
        const unsupported = state.soc && c.compat?.soc && !c.compat.soc.includes(state.soc);
        const why = unsupported ? c.unsupportedReason?.[state.soc] ?? `not supported on ${SOCS[state.soc]}` : "";
        const checked = state.components.includes(c.id);
        return `<li class="${unsupported ? "unsupported" : ""}">
          <label>
            <input type="checkbox" value="${c.id}"${checked ? " checked" : ""}${unsupported && !checked ? " disabled" : ""}>
            <span><strong>${esc(c.title)}</strong> <small class="track">${esc(c.track)}</small><br>${esc(c.summary)}
            ${why ? `<br><em>${esc(why)}</em>` : ""}</span>
          </label>
        </li>`;
      })
      .join("");
    return `<fieldset><legend>${esc(g.title)}</legend><ul>${items}</ul></fieldset>`;
  }).join("");
  const ideas = (catalogue.recipes || [])
    .map((r, i) => `<button type="button" class="idea" data-idea="${i}">${esc(r.title)}</button>`)
    .join("");
  const socs = Object.entries(SOCS).map(([v, t]) => `<option value="${v}"${v === state.soc ? " selected" : ""}>${esc(t)}</option>`).join("");
  return `${ideas ? `<p class="ideas"><span>Ideas:</span> ${ideas}</p>` : ""}
    <div class="picker">${groups}</div>
    <div class="options">
      <label>Your camera's chip <select id="soc">${socs}</select></label>
      <label>App name <input id="appName" value="${esc(state.appName)}" placeholder="my_solution" pattern="[a-z][a-z0-9_]*" maxlength="31"></label>
    </div>`;
}

function render() {
  writeHash(state);
  document.getElementById("pick").innerHTML = picker();
  const out = document.getElementById("result");
  if (!state.components.length) {
    out.innerHTML = `<p class="hint">Pick at least one component above, or start from one of the ideas. You'll get a guide that builds the app with you, one part at a time.</p>`;
    return;
  }
  const titles = state.components.map((id) => catalogue.components[id].json.title);
  const appName = state.appName || "my_solution";
  // A ready-made idea keeps its own title; otherwise the parts' names make one.
  const same = (a, b) => a.length === b.length && a.every((x) => b.includes(x));
  const idea = (catalogue.recipes || []).find((r) => same(r.components, state.components));
  const named = titles.map((t, i) => (i ? lowerFirst(t) : t));
  const title = idea ? idea.title : named.length > 1 ? `${named.slice(0, -1).join(", ")} and ${named.at(-1)}` : named[0];
  const result = generate(catalogue, {
    components: state.components,
    soc: state.soc || undefined,
    appName,
    title,
  });
  if (!result.ok) {
    out.innerHTML = `<div class="callout warning"><strong>These don't work together yet</strong><ul>${result.problems.map((p) => `<li>${esc(p)}</li>`).join("")}</ul></div>`;
    return;
  }
  out.innerHTML = `<div class="downloads">
      <button type="button" class="btn btn-outline" id="getSteps">Download every step (.zip)</button>
      <button type="button" class="btn btn-outline" id="getFinal">Download the reference solution (.zip)</button>
    </div>
    <article class="prose">${marked.parse(result.guide)}</article>`;
  // A download button for each step's files, under its heading.
  out.querySelectorAll("article h2").forEach((h2) => {
    const m = h2.textContent.match(/^#?Step (\d+):/);
    if (!m) return;
    const step = result.steps[Number(m[1]) - 1];
    const button = document.createElement("button");
    button.type = "button";
    button.className = "step-files";
    button.textContent = `Files after step ${step.n} (.zip)`;
    button.addEventListener("click", () => download(`${appName}-step-${step.n}.zip`, filesOf(appName, step.files)));
    h2.after(button);
  });
  // Section links keep the selection in the address, so they can be shared.
  out.querySelectorAll("a.anchor").forEach((a) => {
    const id = a.getAttribute("href").slice(1);
    a.href = `#${stateQuery(state)}&s=${encodeURIComponent(id)}`;
    a.addEventListener("click", (e) => {
      e.preventDefault();
      history.replaceState(null, "", a.getAttribute("href"));
      document.getElementById(id)?.scrollIntoView();
    });
  });
  document.getElementById("getFinal").addEventListener("click", () => download(`${appName}.zip`, filesOf(appName, result.project)));
  document.getElementById("getSteps").addEventListener("click", () =>
    download(`${appName}-steps.zip`, [
      { path: `${appName}-steps/GUIDE.md`, text: result.guide },
      ...result.steps.flatMap((s) => filesOf(`${appName}-steps/step-${s.n}`, s.files)),
    ]),
  );
}

root.addEventListener("change", (e) => {
  if (e.target.matches("input[type=checkbox]")) {
    const id = e.target.value;
    state.components = e.target.checked ? [...state.components, id] : state.components.filter((x) => x !== id);
  } else if (e.target.id === "soc") {
    state.soc = e.target.value;
  } else if (e.target.id === "appName") {
    state.appName = e.target.validity.valid ? e.target.value : "";
  } else return;
  render();
});

root.addEventListener("click", (e) => {
  const idea = e.target.closest("[data-idea]");
  if (idea) {
    const r = catalogue.recipes[Number(idea.dataset.idea)];
    state = { ...state, components: [...r.components], appName: r.appName };
    render();
  }
  const copy = e.target.closest(".code .copy");
  if (copy) {
    const code = copy.parentElement.querySelector("code").innerText;
    navigator.clipboard.writeText(code).then(() => {
      copy.textContent = "Copied";
      setTimeout(() => (copy.textContent = "Copy"), 1500);
    });
  }
});

render();
if (wantedSection) document.getElementById(wantedSection)?.scrollIntoView();
