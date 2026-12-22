---
title: A web page for your app
summary: Serve your own web page from the camera, and give it a small API that runs inside your app, safely behind the camera's login.
time: 45 to 90 minutes
needs: Lesson 2
code: yes
---

# Lesson 4: A web page for your app

## What you'll learn

- How the Axis device serves your app's static files (HTML, JavaScript, CSS)
- How to add a live **API** to your app with the device's **reverse proxy**, so the device handles login and HTTPS for you
- How the page and the app talk to each other with `fetch` and JSON
- Why your app should never open a port to the network itself
- How to stop another website from using your login to change something in your app

## The idea

Parameters (lesson 2) get you a settings form for free. When you want more, like live status, buttons, charts or a custom layout, your app ships its own web page.

That takes two pieces:

1. **Static files** in `app/html/` are served by the Axis device itself. The manifest's `settingPage` makes the app's **Open** button point at `index.html`.
2. **The API** is a tiny web server inside your app, listening only on `127.0.0.1` (the Axis device itself). The device's **reverse proxy** forwards `/local/tut_webui/api/...` to it, **but only after the user has logged in** with the right access level.

```json
"configuration": {
  "settingPage": "index.html",
  "reverseProxy": [
    { "apiPath": "api", "target": "http://localhost:2300", "access": "admin" }
  ]
}
```

> [!IMPORTANT]
> **Listen on 127.0.0.1, never on all interfaces.** Because your server is only reachable through the device's proxy, you get the device's login, users, HTTPS certificates and brute-force protection for free. An app that opens its own port to the network has to do all of that itself, and usually doesn't.

![The browser talks only to the camera's web server. Page requests are answered from your web files; API calls go through the login check to your app on 127.0.0.1:2300. The network can't reach port 2300 directly.](images/how-it-works.webp)

## Build, install and run

If you opened a new terminal, load `camera.env` first. Then move to this lesson's folder, and build, install and start the app:

<!-- tabs:install -->
### cam.sh

```sh
cd ~/acap/Axis_ACAP_Tutorials/lessons/04-web-ui
./build.sh
cam.sh install build/Tutorial_Web_UI_1_0_2_aarch64.eap
cam.sh start tut_webui
```

### curl

```sh
cd ~/acap/Axis_ACAP_Tutorials/lessons/04-web-ui
./build.sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" -F packfil=@build/Tutorial_Web_UI_1_0_2_aarch64.eap \
  "http://$CAM/axis-cgi/applications/upload.cgi"
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=start&package=tut_webui"
```
<!-- /tabs -->

Now go to **Apps** on the camera's web page and click **Open** on **Tutorial Web UI**. The **Open** button is there because the manifest has a `settingPage`.

![Tutorial Web UI in the Apps list, running, with an Open button](images/app-card.webp)

## What you should see

A small page with the app's uptime, a click counter and its message.

![The Tutorial Web UI page showing uptime, two clicks and the message, with Click me and Save buttons](images/page.webp)

Click **Click me** and the counter goes up; type a new message and click **Save**. The page refreshes itself every two seconds.

Try the API directly, too:

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" "http://$CAM/local/tut_webui/api/status"
curl --anyauth -u "$CAM_USER:$CAM_PASS" -X POST -H 'X-Tut-Action: 1' \
  "http://$CAM/local/tut_webui/api/click"
curl --anyauth -u "$CAM_USER:$CAM_PASS" -X POST -H 'X-Tut-Action: 1' --data 'Saved from curl' \
  "http://$CAM/local/tut_webui/api/message"
```

```text
{"uptime": 3, "clicks": 0, "message": "Hello from the web UI lesson"}
{"uptime": 3, "clicks": 1, "message": "Hello from the web UI lesson"}
{"ok": true}
```

The two `POST` requests carry an extra header, `X-Tut-Action`. Leave it out, and the app refuses the request:

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" -X POST "http://$CAM/local/tut_webui/api/click"
```

```text
missing X-Tut-Action header
```

[Stop other websites](#stop-other-websites) below explains why. And without logging in:

```sh
curl -s -o /dev/null -w '%{http_code}\n' "http://$CAM/local/tut_webui/api/status"
```

```text
401
```

The camera refused the request before it ever reached your app. That's the reverse proxy doing its job.

## How the code works

### The page

[`app/html/index.html`](app/html/index.html) is plain HTML and JavaScript, with no framework. The important detail is that it uses **relative** URLs:

```js
const headers = { "X-Tut-Action": "1" };
const response = await fetch("api/" + path, { ...options, headers });
```

The page lives at `/local/tut_webui/index.html`, so `api/status` resolves to `/local/tut_webui/api/status`, which the camera forwards to the app. The browser already has the login session, so `fetch` needs no credentials. `fetch` returns a promise (a value that arrives later), and `await` waits for it. `{ ...options, headers }` is a copy of `options` with the header added; [Stop other websites](#stop-other-websites) says what it is for.

### The server

[`app/main.c`](app/main.c) uses GLib's `GSocketService`, which plugs into the same main loop as the timers and callbacks from lesson 2:

```c
GSocketService* service = g_socket_service_new();
GInetAddress* loopback  = g_inet_address_new_loopback(G_SOCKET_FAMILY_IPV4);
GSocketAddress* address = g_inet_socket_address_new(loopback, PORT);
g_socket_listener_add_address(G_SOCKET_LISTENER(service), address, G_SOCKET_TYPE_STREAM,
                              G_SOCKET_PROTOCOL_TCP, NULL, NULL, &error);
g_signal_connect(service, "incoming", G_CALLBACK(on_request), &app);
g_socket_service_start(service);
```

A **signal** is a named notification that a GLib object sends when something happens. `g_signal_connect` says which function to call each time the object sends it. Here the `GSocketService` sends `incoming` for every new connection, and that calls `on_request`.

For each connection, `on_request` reads the request, looks at the method and path, and writes a response:

```c
if (g_str_equal(method, "POST") && !has_action_header) {
    respond(out, "403 Forbidden", "text/plain", "missing X-Tut-Action header\n");
} else if (g_str_equal(method, "GET") && g_str_has_suffix(path, "/status")) {
    send_status(app, out);
} else if (g_str_equal(method, "POST") && g_str_has_suffix(path, "/click")) {
    app->clicks++;
    send_status(app, out);
}
```

Matching on the *end* of the path keeps it working whatever prefix the proxy forwards.

> [!NOTE]
> This hand-written server is deliberately small so you can read all of it. It handles one short request at a time, which is plenty for a settings page. For bigger APIs, use an HTTP library; the official examples use [CivetWeb](https://github.com/AxisCommunications/acap-native-sdk-examples/tree/main/web-server).

### Stop other websites

While you are logged in to the camera, your browser adds your login to *every* request it sends there, also when another website makes the request. A page somewhere on the internet could hold a hidden form that posts to `http://<camera address>/local/tut_webui/api/message`, and the camera would let it through to your app. This is **cross-site request forgery**.

That's why the app refuses a `POST` without the header `X-Tut-Action`:

```c
has_action_header = strstr(headers, "\r\nx-tut-action:") != NULL;
```

A form can't add a header of its own. A script on another website can try, but then the browser first asks the camera whether that website may do so, and the camera doesn't say yes. The name and value of the header don't matter and aren't a secret: what counts is that it is there. Use a name of your own in your own app.

A `GET` isn't checked, so it must never change anything.

> [!NOTE]
> The header protects your app's API only. It changes nothing for the camera's own APIs, so it's still wise not to visit other websites while you're logged in to a camera as an administrator.

### Saving a message as a parameter

`save_message` stores the text with `ax_parameter_set`, so it survives restarts and also shows up in the regular **Settings** form. It replaces line breaks with spaces first, because a parameter with a line break makes the next app upgrade fail.

### Building JSON safely

`json_string()` escapes quotes, backslashes and control characters. Never paste user text straight into JSON, or one `"` in a message breaks your page.

## Try it yourself

1. **A reset button.** Add `POST api/reset`, which sets `clicks` back to 0, and a button for it on the page.
2. **Show the camera's time.** Add the current time to `api/status` with `g_date_time_new_now_local()` and `g_date_time_format()`, and show it on the page.
3. **Operator access.** Change `"access": "admin"` to `"operator"` and log in with an operator account. What can that user do now? Which access level would you choose for a page that only *shows* data?
4. **Dark mode.** The page already follows the computer's light or dark preference with `prefers-color-scheme`. Change the colors to match your taste.

## Build it yourself

Would you rather write the code than read it? The `exercise` folder is this lesson's app with the important pieces taken out, and a `TODO` comment where each one was. Fill them in, with *How the code works* above as your guide, then build and install it as before:

```sh
cd ~/acap/Axis_ACAP_Tutorials/lessons/04-web-ui/exercise
./build.sh
```

<!-- exercise-steps -->

1. `app/manifest.json`: In configuration, add a reverseProxy entry with apiPath `api`, target `http://localhost:2300` and access `admin`, so the camera forwards /local/tut_webui/api/... to the app.

   <details><summary>Hint</summary>

   reverseProxy is a list inside configuration, next to settingPage. Each entry has apiPath, target and access.

   </details>

2. `app/main.c`: Listen on 127.0.0.1, port PORT: add that address to the service with g_socket_listener_add_address() (log the error and return EXIT_FAILURE if it fails), connect on_request to the service's incoming signal, and start the service.

   <details><summary>Hint</summary>

   The address is 127.0.0.1, the loopback, so only the camera's own web server can reach the app. g_inet_socket_address_new() turns the address and PORT into a socket address; free both after adding it. The signal is called "incoming".

   </details>

3. `app/main.c`: Answer POST .../click: add one to app->clicks and send the status, like GET .../status above.

   <details><summary>Hint</summary>

   GET .../status above already shows how to check the method and the end of the path, and send_status() writes the answer.

   </details>

4. `app/html/index.html`: Fetch "api/" + path with options and the header X-Tut-Action (any value), throw an Error if the answer isn't ok (say its status), and return the answer's JSON.

   <details><summary>Hint</summary>

   { ...options, headers: { "X-Tut-Action": "1" } } is a copy of options with the header added. fetch() returns a promise: await it. response.ok is false for a 4xx or 5xx answer, and response.json() is a promise too.

   </details>

<!-- /exercise-steps -->

The app builds with the TODOs still open, but the page only works once all four are done. TODO 1 is in the manifest, so reinstall the app after changing it. Stuck? Open a step's hint above, or run `./check.sh` in the `exercise` folder: it shows only the lines where your files differ from the lesson's. The finished code is in [`app/`](app/).

## Build it with AI

An AI assistant can explain this app, change it, and help when something breaks. [Lesson 6](../06-ai/README.md) sets up VS Code with GitHub Copilot for these lessons and shows how to review what it does; if you haven't done it yet, come back to this section afterwards. The prompts work in other AI assistants too. Try the *Change it* exercise below yourself first, then with the assistant, and compare.

**Understand it.** In **Ask** mode:

```text
In lessons/04-web-ui, follow a click on the page's button from the browser to main.c and back. Which URL does the page call, and why doesn't it start with a slash?
```

**Change it.** This is exercise 1 from *Try it yourself*. In **Agent** mode:

```text
In lessons/04-web-ui, add POST api/reset, which sets the click counter back to 0, and a Reset button on the page that calls it. Then build the lesson with ./build.sh and fix any errors.
```

**Check its work** before you keep it:

- The page calls `api/reset`, without a leading slash. Behind the camera's reverse proxy, `/api/reset` would go to the camera's own web server, not to your app.
- The button uses the page's `call()`, which sends the `X-Tut-Action` header. With a `fetch` of its own and no header, the app answers 403.
- Only `POST` resets the counter. A `GET` of `api/reset` should answer 404.

**When it goes wrong**, paste the exact lines, not a description of them:

```text
The Reset button does nothing. The browser's developer tools (F12 -> Network) show this request and answer:
<paste the request URL, status and response>
```

> [!NOTE]
> **What we saw.** Copilot added the handler and the button. We clicked twice and reset with curl: the counter went 1, 2, 0.

## If something goes wrong

<details>
<summary>The page says "The app did not answer: 503"</summary>

The camera couldn't reach your app on port 2300. Check that the app is running, and look for `Could not listen on 127.0.0.1:2300` in its log: another app may already use that port. Pick a different port in both `main.c` and the manifest.

</details>

<details>
<summary>The page shows, but the API returns 404</summary>

The `apiPath` in the manifest and the path in `fetch` must match (`api` here). Check also that the app handles the path: it answers `404 not found` for anything else.

</details>

<details>
<summary>The API returns 403 and "missing X-Tut-Action header"</summary>

A `POST` needs the header `X-Tut-Action`. In the page, send requests with `call()`, which adds it. With curl, add `-H 'X-Tut-Action: 1'`.

</details>

<details>
<summary>There's no Open button</summary>

`settingPage` must name a file that exists in `app/html/`. Rebuild after adding it.

</details>

## Axis's examples

Axis's own example code for the same thing, to compare with:

- [`web-server`](https://github.com/AxisCommunications/acap-native-sdk-examples/tree/main/web-server): a web server behind the camera's reverse proxy.

## Next

Your app now has everything a real product needs: settings, events and a web interface. The next lesson, [lesson 5](../05-debugging/README.md), is about what to do when it doesn't work.
