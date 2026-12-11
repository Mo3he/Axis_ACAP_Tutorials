# Contributing

Corrections, clearer explanations and new lessons are all welcome. If a step didn't work for you, an issue with your camera model, AXIS OS version, operating system and runtime (Docker or Podman) helps the most. [BACKLOG.md](BACKLOG.md) lists what's planned for later.

## Lesson layout

Every lesson is a folder under `lessons/` named `NN-short-name`:

```text
lessons/06-example/
├── README.md     the lesson text, with front matter (title, summary, time, needs, code)
├── build.sh      copied unchanged from another lesson
├── Dockerfile    builds the app from this folder (see an existing lesson)
├── app/          manifest.json, LICENSE, Makefile, C code, html/
└── images/       WebP images only
```

A lesson without a `Dockerfile` (like `00-setup`) is text only. Every lesson must build from its own folder, so it can be copied out as a starting point. `build-all.sh` fails if a lesson's `build.sh` differs from the others.

Each README follows the same sections, in this order: *What you'll learn*, *The idea*, *Build, install and run*, *What you should see*, *How the code works*, *Try it yourself*, *Build it with AI*, *If something goes wrong*, *Axis's examples* (links to Axis's own example code for the same API, where there is one), *Next*. Show real log output from a camera, not invented output.

*Build it with AI* has three prompts for an AI assistant (understand, change, and when it goes wrong) and what to check in the result. Test the *change* prompt for real: run it with GitHub Copilot in agent mode in a fresh copy of the repository, build the result, run it on a camera, and write down what you saw, including the assistant's mistakes. The *change* prompt names the lesson folder and ends with "Then build the lesson with ./build.sh and fix any errors."

`AGENTS.md` tells AI assistants how this repository works. The Foundations repository has the shared part; keep the track repositories' copies in step with it. `.vscode/` and `tools/sdk-headers.sh` are the same in every repository.

## Writing style

- Short sentences, active voice, second person ("you").
- American spelling, sentence-case headings, no em dashes.
- `AXIS OS` for the operating system, `->` for menu paths (**System -> Events**).
- Every code block has a language. Explain each new API the first time it appears.
- Callouts use GitHub syntax (`> [!NOTE]`, `> [!TIP]`, `> [!WARNING]`, `> [!IMPORTANT]`).
- OS or runtime specific steps go in tabs: `<!-- tabs:os -->`, then a `### Windows` / `### macOS` / `### Linux` heading per tab, then `<!-- /tabs -->`.
- Folder layouts use a fenced block with the language `tree`: the usual box-drawing tree, four characters per level, names ending in `/` are folders, and a description after two or more spaces. Start a description with `(built)` for output the build creates. The site draws it with icons; GitHub shows the text.
- Diagrams, including who-talks-to-whom flows, are SVG boxes and arrows (see *Images*), never sequence charts.
- When a lesson uses a helper script (`build.sh`, `cam.sh`, `train.sh`), explain what it does and how, and show the commands to do the same without it.

## App conventions

- `appName` is `tut_<name>` in this repository; `friendlyName` uses letters, digits, spaces, `-` and `_` only (a colon breaks the package file name).
- Manifest schema `2.0.0`, non-root (no `user` field), `compatibleOsVersions` from `12.10.68` to `13`.
- Placeholder vendor details (`"vendor": "Your name"`, `"vendorId": "0000000000"`, `"vendorUrl": "https://example.com"`). `build.sh` replaces them from `VENDOR` and `VENDOR_ID`; the CI build takes those from the repository variables `ACAP_VENDOR` and `ACAP_VENDOR_ID`, so its release drafts can be signed.
- Apps never listen on a network interface; web APIs listen on `127.0.0.1` behind `reverseProxy`.
- Compile with `-Wall -Wextra -Werror`, and log every failure with the reason.

## Images

Diagrams are drawn as SVG (`images/name.svg`, see lesson 4) and linked in the Markdown as `images/name.webp`: the site embeds the SVG so it follows the light and dark theme, and `npm run site` renders the WebP copy that GitHub shows. All other images are **WebP only**, cropped to what matters, and never show live video or anything private. Camera UI screenshots come from `tools/screenshots.mjs`, which writes WebP directly:

```sh
npm ci
CAM=... CAM_USER=... CAM_PASS=... npm run screenshots
```

Add a new shot to the `SHOTS` list in that file rather than taking screenshots by hand, so they can be refreshed when AXIS OS changes.

## Exercises

A lesson can have a fill-in-the-TODO exercise. List the pieces to take out of the lesson's files in `lessons/NN-name/exercise.json` (see the comment at the top of `tools/exercises.mjs`). `npm run site` then makes `exercise/`, a copy of the lesson with a `TODO` comment in place of each piece, and writes the step list into the lesson's *Build it yourself* section, between the `exercise-steps` markers. Don't edit `exercise/` by hand: change the lesson or `exercise.json`. CI fails if `exercise/` doesn't match.

## Before you open a pull request

```sh
./build-all.sh        # every lesson builds, both architectures
npm run site          # regenerate docs/ and commit it with your change
```

Install and run the lessons you changed on a camera, and update `CHANGELOG.md`.

## Adding a track

A track is its own repository named `Axis_ACAP_Tutorial_<Topic>`, with the same layout, `build-all.sh`, `tools/` and `site/` files as this one. Start from an existing track, set `repo`, titles and `tracks` in `site/site.json`, and add the track to `site/site.json` in this repository so it appears on the start page.
