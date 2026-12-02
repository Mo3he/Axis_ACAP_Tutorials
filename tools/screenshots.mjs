#!/usr/bin/env node
// Capture the camera screenshots used in the lessons, straight to WebP.
//
//   export CAM=192.168.0.90 CAM_USER=root CAM_PASS=secret   (CAM_SCHEME=https for HTTPS)
//   npm run screenshots                 # every shot
//   npm run screenshots -- rule         # only shots whose name contains "rule"
//
// The tutorial apps must be installed on the camera first. Screenshots are
// cropped to the element that matters and never include live video: a shot
// fails if a <video> or <canvas> is visible in it. Images are written as WebP
// only; no PNG or JPEG files are created.

import path from "node:path";
import { fileURLToPath } from "node:url";
import { chromium } from "playwright";
import sharp from "sharp";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const { CAM, CAM_USER, CAM_PASS } = process.env;
const SCHEME = process.env.CAM_SCHEME || "http";
if (!CAM || !CAM_USER || !CAM_PASS) {
  console.error("Set CAM, CAM_USER and CAM_PASS first (see lessons/00-setup).");
  process.exit(1);
}
const BASE = `${SCHEME}://${CAM}`;
const UI = `${BASE}/camera/index.html#`;

async function save(page, locatorOrBox, file, { padding = 12 } = {}) {
  await settle(page);
  await hideNotifications(page);
  const box = typeof locatorOrBox.boundingBox === "function" ? await locatorOrBox.boundingBox() : locatorOrBox;
  if (!box) throw new Error(`nothing to capture for ${file}`);
  const clip = {
    x: Math.max(0, box.x - padding),
    y: Math.max(0, box.y - padding),
    width: box.width + padding * 2,
    height: box.height + padding * 2,
  };
  const media = await page.evaluate((c) => {
    return [...document.querySelectorAll("video, canvas")].some((el) => {
      const r = el.getBoundingClientRect();
      const visible = r.width > 40 && r.height > 40 && getComputedStyle(el).visibility !== "hidden";
      const overlaps = r.right > c.x && r.left < c.x + c.width && r.bottom > c.y && r.top < c.y + c.height;
      return visible && overlaps;
    });
  }, clip);
  if (media) throw new Error(`${file}: live video is visible in the shot, refusing to save it`);
  await hideNotifications(page);
  const out = path.join(ROOT, file);
  await sharp(await page.screenshot({ clip })).webp({ quality: 85 }).toFile(out);
  console.log("saved", path.relative(ROOT, out));
}

// Dialogs fade and grow in; a shot taken mid-animation is see-through.
async function settle(page) {
  await page.evaluate(() => Promise.all(document.getAnimations().map((a) => a.finished.catch(() => {}))));
  await page.waitForTimeout(400);
}

// Notifications from the camera (tips, warnings) can cover what we want to show.
async function hideNotifications(page) {
  await page.evaluate(() => {
    const leaves = [...document.querySelectorAll("body *")].filter(
      (el) => el.childElementCount === 0 && /Don.t show again/.test(el.textContent),
    );
    for (const leaf of leaves) {
      let box = leaf;
      while (box && getComputedStyle(box).position !== "fixed") box = box.parentElement;
      if (box) box.style.setProperty("display", "none", "important");
    }
    document.querySelectorAll(".fui-Toast, .fui-Toaster").forEach((el) => (el.style.visibility = "hidden"));
  });
}

function union(a, b) {
  const x = Math.min(a.x, b.x);
  const y = Math.min(a.y, b.y);
  return { x, y, width: Math.max(a.x + a.width, b.x + b.width) - x, height: Math.max(a.y + a.height, b.y + b.height) - y };
}

async function openApps(page) {
  await page.goto(`${UI}/apps`, { waitUntil: "networkidle" });
  await page.getByText("Allow unsigned apps").waitFor();
}

// The card of one app on the Apps page: the innermost block with its name and switch.
const appCard = (page, name) =>
  page.locator("div").filter({ has: page.getByText(name, { exact: true }) }).filter({ has: page.getByRole("switch") }).last();

const SHOTS = [
  {
    name: "allow-unsigned",
    async run(page) {
      await openApps(page);
      const toolbar = page
        .locator("div")
        .filter({ has: page.getByRole("button", { name: "Add app" }) })
        .filter({ has: page.getByText("Allow unsigned apps") })
        .last();
      await save(page, toolbar, "lessons/00-setup/images/allow-unsigned.webp");
    },
  },
  {
    name: "app-card",
    async run(page) {
      await openApps(page);
      const card = appCard(page, "Tutorial Hello");
      await card.scrollIntoViewIfNeeded();
      await save(page, card, "lessons/01-hello/images/app-card.webp");
    },
  },
  {
    name: "app-menu",
    async run(page) {
      await openApps(page);
      const card = appCard(page, "Tutorial Hello");
      await card.scrollIntoViewIfNeeded();
      await card.getByRole("button").last().click();
      const menu = page.getByRole("menu");
      await menu.waitFor();
      await page.waitForTimeout(600); // let the menu finish fading in
      await save(page, union(await card.boundingBox(), await menu.boundingBox()), "lessons/01-hello/images/app-menu.webp");
      await page.keyboard.press("Escape");
    },
  },
  {
    name: "settings",
    async run(page) {
      await openApps(page);
      const card = appCard(page, "Tutorial Parameters");
      await card.scrollIntoViewIfNeeded();
      await card.getByRole("button").last().click();
      await page.getByRole("menuitem", { name: "Settings" }).click();
      const dialog = page.getByRole("dialog").first();
      await dialog.getByText("Interval seconds").waitFor();
      await save(page, dialog, "lessons/02-parameters/images/settings.webp", { padding: 0 });
      await dialog.getByRole("button", { name: "Cancel" }).click();
    },
  },
  {
    name: "rule",
    async run(page) {
      // The rule is filled in for the picture and then cancelled, never saved.
      await page.goto(`${UI}/system/events/rules`, { waitUntil: "networkidle" });
      await page.getByRole("button", { name: /Add a rule/i }).first().click();
      const dialog = page.getByRole("dialog").first();
      await dialog.getByRole("textbox").first().fill("Tutorial switch");
      await dialog.getByRole("combobox").first().click();
      await page.getByRole("option", { name: "Switch", exact: true }).click();
      await dialog.getByRole("combobox").last().click();
      await page.getByRole("option", { name: "Use overlay text while the rule is active", exact: true }).click();
      await page.waitForTimeout(800);
      await dialog.getByPlaceholder("Select one or more channels").click();
      await page.getByRole("option").first().click();
      // Close the channel list without closing the dialog (Escape would close both).
      await dialog.getByText("Video channels").click();
      await page.waitForTimeout(300);
      const text = dialog.getByRole("textbox").last();
      await text.fill("Switch is ON");
      await page.waitForTimeout(400);
      await save(page, dialog, "lessons/03-events/images/rule.webp", { padding: 0 });
      await dialog.getByRole("button", { name: "Cancel" }).click();
    },
  },
  {
    name: "webui-card",
    async run(page) {
      await page.request.get(`${BASE}/axis-cgi/applications/control.cgi?action=start&package=tut_webui`);
      await openApps(page);
      const card = appCard(page, "Tutorial Web UI");
      await card.scrollIntoViewIfNeeded();
      await card.getByRole("button", { name: "Open" }).waitFor();
      await save(page, card, "lessons/04-web-ui/images/app-card.webp");
    },
  },
  {
    name: "webui-page",
    async run(page) {
      await page.setViewportSize({ width: 760, height: 620 });
      await page.goto(`${BASE}/local/tut_webui/index.html`, { waitUntil: "networkidle" });
      await page.getByText("Running for").waitFor();
      await page.getByRole("button", { name: "Click me" }).click();
      await page.getByRole("button", { name: "Click me" }).click();
      await page.waitForTimeout(500);
      await save(page, page.locator("main"), "lessons/04-web-ui/images/page.webp", { padding: 24 });
    },
  },
];

const only = process.argv[2];
const browser = await chromium.launch();
let failed = 0;
for (const shot of SHOTS.filter((s) => !only || s.name.includes(only))) {
  const context = await browser.newContext({
    httpCredentials: { username: CAM_USER, password: CAM_PASS },
    ignoreHTTPSErrors: true,
    viewport: { width: 1280, height: 900 },
    deviceScaleFactor: 2,
    colorScheme: "light",
  });
  const page = await context.newPage();
  try {
    await shot.run(page);
  } catch (error) {
    failed++;
    console.error(`FAILED ${shot.name}: ${error.message.split("\n")[0]}`);
  }
  await context.close();
}
await browser.close();
process.exit(failed ? 1 : 0);
