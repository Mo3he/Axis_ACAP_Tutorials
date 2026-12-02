#!/usr/bin/env node
// Build the tutorial website in docs/ from Markdown.
//
//   npm run site            (or: node tools/build-site.mjs)
//
// Inputs
//   site/site.json             site title, repo, hero text, track list
//   site/start.md              the "Start here" landing page
//   lessons/NN-name/README.md  one page per lesson (front matter + Markdown)
//   lessons/NN-name/images/    WebP images used by that lesson
//   site/base.css              the shared look of axis.mohome.net project pages
//   site/tutorial.css          styles for lesson pages
//
// Output: docs/ (served at https://axis.mohome.net/<repo>/). Commit it.
//
// Markdown extras (all still readable on GitHub):
//   > [!NOTE] / [!TIP] / [!WARNING] / [!IMPORTANT]   callout boxes
//   <!-- tabs:os --> ... ### Linux ... ### macOS ... <!-- /tabs -->
//       each "###" heading inside becomes a tab; the reader's choice is
//       remembered per group ("os", "runtime", ...) across pages.

import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { Marked } from "marked";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const OUT = path.join(ROOT, "docs");
const SITE = "https://axis.mohome.net";
const config = JSON.parse(fs.readFileSync(path.join(ROOT, "site/site.json"), "utf8"));
const repoName = config.repo.split("/")[1];
const gh = `https://github.com/${config.repo}`;

const esc = (s) =>
  String(s).replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" })[c]);

const slugify = (text) =>
  text
    .toLowerCase()
    .replace(/<[^>]+>/g, "")
    .replace(/&#39;|&apos;|'/g, "")
    .replace(/&[a-z]+;/g, "")
    .replace(/[^a-z0-9]+/g, "-")
    .replace(/^-|-$/g, "");

function frontMatter(source) {
  const match = source.match(/^---\n([\s\S]*?)\n---\n/);
  if (!match) return { meta: {}, body: source };
  const meta = {};
  for (const line of match[1].split("\n")) {
    const kv = line.match(/^(\w+):\s*(.*)$/);
    if (kv) meta[kv[1]] = kv[2].trim();
  }
  return { meta, body: source.slice(match[0].length) };
}

// Turn "<!-- tabs:group -->" blocks into tab panels before Markdown parsing.
function tabs(markdown, render) {
  return markdown.replace(/<!-- tabs:(\w+) -->\n([\s\S]*?)<!-- \/tabs -->/g, (_, group, inner) => {
    const panels = inner.split(/^### (.+)$/m).slice(1);
    let buttons = "";
    let bodies = "";
    for (let i = 0; i < panels.length; i += 2) {
      const label = panels[i].trim();
      const key = slugify(label);
      buttons += `<button type="button" role="tab" data-tab="${key}" aria-selected="${i === 0}">${esc(label)}</button>`;
      bodies += `<div class="tab-panel" role="tabpanel" data-tab="${key}"${i === 0 ? "" : " hidden"}>${render(panels[i + 1])}</div>`;
    }
    return `<div class="tabs" data-group="${group}"><div class="tab-list" role="tablist">${buttons}</div>${bodies}</div>\n`;
  });
}

function markdownRenderer(linkMap) {
  const marked = new Marked({ gfm: true });
  marked.use({
    renderer: {
      heading({ tokens, depth }) {
        const text = this.parser.parseInline(tokens);
        const id = slugify(text);
        if (depth === 1) return ""; // the page title comes from front matter
        return `<h${depth} id="${id}"><a class="anchor" href="#${id}" aria-hidden="true">#</a>${text}</h${depth}>\n`;
      },
      blockquote({ tokens }) {
        const body = this.parser.parse(tokens);
        const alert = body.match(/^<p>\[!(NOTE|TIP|WARNING|IMPORTANT|CAUTION)\]\s*/);
        if (!alert) return `<blockquote>${body}</blockquote>\n`;
        const kind = alert[1].toLowerCase();
        const title = { note: "Note", tip: "Tip", warning: "Warning", important: "Important", caution: "Caution" }[kind];
        return `<div class="callout ${kind}"><strong>${title}</strong>${body.replace(alert[0], "<p>")}</div>\n`;
      },
      link({ href, title, tokens }) {
        const text = this.parser.parseInline(tokens);
        const target = linkMap(href);
        const external = /^https?:/.test(target) && !target.startsWith(SITE);
        return `<a href="${esc(target)}"${title ? ` title="${esc(title)}"` : ""}${external ? ' target="_blank" rel="noopener"' : ""}>${text}</a>`;
      },
      image({ href, title, text }) {
        return `<figure><img src="${esc(href)}" alt="${esc(text)}" loading="lazy">${title ? `<figcaption>${esc(title)}</figcaption>` : ""}</figure>`;
      },
      code({ text, lang }) {
        const label = lang ? `<span class="lang">${esc(lang)}</span>` : "";
        return `<div class="code">${label}<button type="button" class="copy" aria-label="Copy code">Copy</button><pre><code>${esc(text)}</code></pre></div>\n`;
      },
    },
  });
  const render = (md) => marked.parse(tabs(md, (inner) => marked.parse(inner)));
  return render;
}

function loadLessons() {
  const dir = path.join(ROOT, "lessons");
  return fs
    .readdirSync(dir)
    .filter((name) => /^\d\d-/.test(name) && fs.existsSync(path.join(dir, name, "README.md")))
    .sort()
    .map((name) => {
      const { meta, body } = frontMatter(fs.readFileSync(path.join(dir, name, "README.md"), "utf8"));
      return { name, number: Number(name.slice(0, 2)), meta, body, dir: path.join(dir, name) };
    });
}

// Links written for GitHub (../02-x/README.md, ../../app/main.c) become site links.
function linkMapper(fromLesson) {
  return (href) => {
    if (/^(https?:|mailto:|#)/.test(href)) return href;
    const [target, hash = ""] = href.split("#");
    const anchor = hash ? `#${hash}` : "";
    const lessonReadme = target.match(/^(?:\.\.\/)?(\d\d-[\w-]+)\/(?:README\.md)?$/);
    if (lessonReadme) return `${fromLesson ? "../" : ""}${lessonReadme[1]}/${anchor}`;
    if (target === "README.md" || target === "") return anchor || "./";
    if (/^images\//.test(target)) return target + anchor;
    // Anything else is a file in the repository: link to it on GitHub.
    const base = fromLesson ? `lessons/${fromLesson}/` : "";
    const resolved = path.posix.normalize(base + target);
    if (resolved === "README.md") return (fromLesson ? "../" : "./") + anchor;
    const kind = target.endsWith("/") ? "tree" : "blob";
    return `${gh}/${kind}/main/${resolved}${anchor}`;
  };
}

const ICONS = {
  sun: '<svg id="iconSun" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><circle cx="12" cy="12" r="5"/><line x1="12" y1="1" x2="12" y2="3"/><line x1="12" y1="21" x2="12" y2="23"/><line x1="4.22" y1="4.22" x2="5.64" y2="5.64"/><line x1="18.36" y1="18.36" x2="19.78" y2="19.78"/><line x1="1" y1="12" x2="3" y2="12"/><line x1="21" y1="12" x2="23" y2="12"/><line x1="4.22" y1="19.78" x2="5.64" y2="18.36"/><line x1="18.36" y1="5.64" x2="19.78" y2="4.22"/></svg>',
  moon: '<svg id="iconMoon" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" style="display:none" aria-hidden="true"><path d="M21 12.79A9 9 0 1 1 11.21 3 7 7 0 0 0 21 12.79z"/></svg>',
};

function page({ title, description, depth, body, canonical }) {
  const up = depth ? "../" : "";
  return `<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>${esc(title)}</title>
  <meta name="description" content="${esc(description)}">
  <link rel="canonical" href="${canonical}">
  <meta property="og:type" content="website">
  <meta property="og:url" content="${canonical}">
  <meta property="og:title" content="${esc(title)}">
  <meta property="og:description" content="${esc(description)}">
  <link rel="stylesheet" href="${up}assets/base.css">
  <link rel="stylesheet" href="${up}assets/tutorial.css">
</head>
<body>
  <div class="top"><div class="wrap">
  <nav>
    <a class="crumb" href="${SITE}/#learn">&larr; All projects &middot; Learn ACAP</a>
    <div class="links">
      ${config.hub && config.repo !== config.hub.repo ? `<a href="${SITE}/${config.hub.repo.split("/")[1]}/" class="opt">All tutorials</a>` : ""}
      <a href="/about/" class="opt">About &amp; contact</a>
      <a href="${gh}" target="_blank" rel="noopener">GitHub</a>
      <button class="theme-toggle" id="themeToggle" type="button" aria-label="Toggle light and dark theme">
        ${ICONS.sun}
        ${ICONS.moon}
      </button>
    </div>
  </nav>
${body}
  <footer>
    <div class="footer-links">
      <a href="${gh}" target="_blank" rel="noopener">GitHub</a>
      <a href="${gh}/issues" target="_blank" rel="noopener">Report an issue</a>
      <a href="/about/">About &amp; contact</a>
      <a href="${SITE}/">All projects</a>
      <a href="https://github.com/sponsors/Mo3he" target="_blank" rel="noopener">Sponsor</a>
      <a href="https://buymeacoffee.com/mo3he" target="_blank" rel="noopener">Buy Me a Coffee</a>
    </div>
    <p>&copy; Mo3he &middot; BSD 3-Clause</p>
    <p class="fine">Independent, community-developed tutorials. Not an official Axis product and not affiliated with, endorsed by, or supported by Axis Communications AB.</p>
  </footer>
  <script src="${up}assets/tutorial.js"></script>
</body>
</html>
`;
}

function sidebar(lessons, current, depth) {
  const up = depth ? "../" : "";
  const items = lessons
    .map((l) => {
      const here = l.name === current ? ' aria-current="page"' : "";
      return `<li><a href="${up}${l.name}/"${here}><span class="num">${l.number}</span>${esc(l.meta.title || l.name)}</a></li>`;
    })
    .join("");
  return `<aside class="lesson-nav" aria-label="Lessons">
      <a class="track-home" href="${up}./">${esc(config.shortTitle)}</a>
      <ol>${items}</ol>
    </aside>`;
}

function build() {
  const lessons = loadLessons();
  fs.rmSync(OUT, { recursive: true, force: true });
  fs.mkdirSync(path.join(OUT, "assets"), { recursive: true });
  for (const file of ["base.css", "tutorial.css", "tutorial.js"]) {
    fs.copyFileSync(path.join(ROOT, "site", file), path.join(OUT, "assets", file));
  }
  const siteImages = path.join(ROOT, "site/images");
  if (fs.existsSync(siteImages)) fs.cpSync(siteImages, path.join(OUT, "images"), { recursive: true });

  // Lesson pages
  lessons.forEach((lesson, i) => {
    const render = markdownRenderer(linkMapper(lesson.name));
    const prev = lessons[i - 1];
    const next = lessons[i + 1];
    const meta = lesson.meta;
    const facts = [
      meta.time && `<span>&#9201; ${esc(meta.time)}</span>`,
      meta.needs && `<span>Needs: ${esc(meta.needs)}</span>`,
      meta.code && `<a href="${gh}/tree/main/lessons/${lesson.name}" target="_blank" rel="noopener">Code on GitHub</a>`,
    ]
      .filter(Boolean)
      .join("");
    const pager = `<nav class="pager" aria-label="Lesson navigation">
        ${prev ? `<a class="prev" href="../${prev.name}/"><small>Previous</small>${esc(prev.meta.title)}</a>` : "<span></span>"}
        ${next ? `<a class="next" href="../${next.name}/"><small>Next</small>${esc(next.meta.title)}</a>` : config.after ? `<a class="next" href="${esc(config.after.href)}"><small>Next</small>${esc(config.after.title)}</a>` : "<span></span>"}
      </nav>`;
    const body = `  <header class="lesson-hero">
    <div class="kicker"><span class="k">${esc(config.shortTitle)} &middot; Lesson ${lesson.number}</span></div>
    <h1>${esc(meta.title)}</h1>
    <p>${esc(meta.summary || "")}</p>
    <div class="facts">${facts}</div>
  </header>
  </div></div>
  <main class="wrap lesson">
    ${sidebar(lessons, lesson.name, 1)}
    <article class="prose">
${render(lesson.body)}
      ${pager}
    </article>
  </main>`;
    const dir = path.join(OUT, lesson.name);
    fs.mkdirSync(dir, { recursive: true });
    const images = path.join(lesson.dir, "images");
    if (fs.existsSync(images)) fs.cpSync(images, path.join(dir, "images"), { recursive: true });
    fs.writeFileSync(
      path.join(dir, "index.html"),
      page({
        title: `${meta.title} | ${config.shortTitle}`,
        description: meta.summary || config.description,
        depth: 1,
        canonical: `${SITE}/${repoName}/${lesson.name}/`,
        body,
      }),
    );
  });

  // Landing page
  const render = markdownRenderer(linkMapper(null));
  const start = frontMatter(fs.readFileSync(path.join(ROOT, "site/start.md"), "utf8"));
  const cards = lessons
    .map(
      (l) => `<li><a href="${l.name}/"><span class="num">${l.number}</span><strong>${esc(l.meta.title)}</strong><span>${esc(l.meta.summary || "")}</span>${l.meta.time ? `<small>${esc(l.meta.time)}</small>` : ""}</a></li>`,
    )
    .join("\n");
  const tracks = (config.tracks || [])
    .map((t) => {
      const soon = t.status === "soon";
      const inner = `<strong>${esc(t.title)}</strong><span>${esc(t.summary)}</span><small>${soon ? "Coming soon" : esc(t.lessons || "")}</small>`;
      return soon ? `<li class="soon"><div>${inner}</div></li>` : `<li><a href="${esc(t.href)}">${inner}</a></li>`;
    })
    .join("\n");
  const landing = `  <header class="hero">
    <div class="kicker"><span class="k">${esc(config.kicker)}</span></div>
    <h1>${config.heroTitle}</h1>
    <p>${esc(config.description)}</p>
    <p class="notice"><strong>Disclaimer:</strong> Independent, community-developed tutorials. Not an official Axis product and not affiliated with, endorsed by, or supported by Axis Communications AB.</p>
    <div class="hero-buttons">
      <a href="${lessons[0] ? lessons[0].name + "/" : "#"}" class="btn btn-primary">${esc(config.startButton || "Start lesson 0")}</a>
      <a href="${gh}" class="btn btn-outline" target="_blank" rel="noopener">Code on GitHub</a>
    </div>
  </header>
  </div></div>
  <main class="wrap landing">
    <article class="prose wide">
${render(start.body)}
    </article>
    <section class="path" id="lessons">
      <h2>${esc(config.lessonsHeading || "Lessons")}</h2>
      <ol class="lesson-cards">
${cards}
      </ol>
    </section>
    ${tracks ? `<section class="path" id="tracks"><h2>${esc(config.tracksHeading || "Then pick a track")}</h2><ul class="track-cards">${tracks}</ul></section>` : ""}
  </main>`;
  fs.writeFileSync(
    path.join(OUT, "index.html"),
    page({ title: config.title, description: config.description, depth: 0, canonical: `${SITE}/${repoName}/`, body: landing }),
  );

  const count = lessons.length + 1;
  checkLinks();
  console.log(`Built ${count} pages into docs/`);
}

// Fail the build when a link points at a page or #anchor that doesn't exist.
function checkLinks() {
  const pages = new Map();
  const walk = (dir) => {
    for (const entry of fs.readdirSync(dir, { withFileTypes: true })) {
      const full = path.join(dir, entry.name);
      if (entry.isDirectory()) walk(full);
      else if (entry.name === "index.html") pages.set(full, fs.readFileSync(full, "utf8"));
    }
  };
  walk(OUT);
  const ids = (html) => new Set([...html.matchAll(/ id="([^"]+)"/g)].map((m) => m[1]));
  const problems = [];
  for (const [file, html] of pages) {
    for (const [, href] of html.matchAll(/href="([^"]+)"/g)) {
      if (/^(https?:|mailto:|\/)/.test(href)) continue;
      const [target, hash] = href.split("#");
      const targetFile = target ? path.resolve(path.dirname(file), target, "index.html") : file;
      if (!pages.has(targetFile)) {
        if (target && fs.existsSync(path.resolve(path.dirname(file), target))) continue;
        problems.push(`${path.relative(OUT, file)}: ${href} (no such page)`);
      } else if (hash && !ids(pages.get(targetFile)).has(hash)) {
        problems.push(`${path.relative(OUT, file)}: ${href} (no such anchor)`);
      }
    }
  }
  if (problems.length) {
    console.error("Broken links:\n  " + problems.join("\n  "));
    process.exit(1);
  }
}

build();
