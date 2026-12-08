## What it does

Adds a page to the camera's web interface: **Apps**, then the app, then **Open**. It has a section for every part you added, with its settings and a **Save** button, and the app's latest log lines at the bottom.

## How it works

The page is one file, `app/html/index.html`, and the manifest names it as the app's `settingPage`. The camera serves it, behind its own login, so the app needs no web server of its own. The page talks to the camera's APIs, as the OpenCV track's settings pages do:

- `param.cgi` reads and saves the settings (`action=list` and `action=update`, under `root.{{appName}}`).
- `systemlog.cgi` gives the app's log.
- The color check, if you added it, also uses `image.cgi` for a picture to draw the area on.

Most sections are made from the settings themselves: a number field for a number with limits, a menu for a choice, a password field for a password (saved only when you type one, as the camera never shows it). The color check brings its own section, the area picker of the OpenCV track, lesson 2.

## How it connects

Saving a section changes the app's settings, exactly like `cam.sh set` does. The app's callback notices, and a new settings snapshot reaches every component: the page needs no code in the app at all. That's the reason the components read their settings from the snapshot every time, instead of once at the start.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
```

In the camera's web interface, open **Apps**, find the app, and choose **Open** (or **Settings**, depending on the AXIS OS version). Change something, save it, and watch the log at the bottom of the page: the app says `Settings changed`.
