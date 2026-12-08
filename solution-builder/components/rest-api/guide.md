## What it does

Gives the app a small web API of its own, reached through the camera's web server, after the camera's login:

| Request | Answer |
| --- | --- |
| `GET /local/{{appName}}/api/status` | the newest reading, state and detections of every part, as JSON |
| `GET /local/{{appName}}/api/events` | a stream that stays open: the same JSON again whenever something changed |

So a script, a dashboard or another system can ask the camera "what do you see now?" without MQTT. If the app has the settings page, the page gets a live status box fed by the stream.

It's the IoT track, lesson 5. There the API served the camera's health readings, which the app read itself; here it serves whatever the other parts report.

## How it works

The web server is lesson 5's, made a class, `RestApi`:

- **Only the camera can reach it.** The constructor listens on `127.0.0.1:2306`, which nothing outside the camera can reach. The manifest's `reverseProxy` tells the camera's own web server to forward `/local/{{appName}}/api/...` there, and only for administrators who have logged in. The app never handles passwords.
- **One request at a time, on the main loop.** `GSocketService` calls `on_incoming()` on the main loop for every new connection. `request()` reads the request line and headers, picks the method and the end of the path, and answers with JSON, `404` or `405`, as in Foundations lesson 4 and IoT lesson 5. A 5-second timeout stops a slow client from holding up the main loop for long.
- **The JSON** is built with Jansson, as in the lesson, in `status_json()`: three objects, `readings`, `states` and `detections`, each keyed by `source/name`, such as `health/temperature`.

What's new is that the API knows nothing about what it reports. `on_message()` keeps the newest message of each kind from every part, by `source/name`, and `status_json()` turns whatever is there into JSON. Add a part to the app, and its results appear in the API without a change here.

### Live status

Asking `api/status` again and again (polling) wastes work, and still shows changes late. Lesson 5's dashboard used **Server-Sent Events** instead, and so does this part:

1. The browser asks for `api/events` once, with JavaScript's `EventSource`.
2. `open_stream()` answers with the headers, but no length, sends the status at once, and keeps the connection in `streams_` rather than closing it.
3. When something changed, `on_timer()` writes the status again to every open stream, as a `data: {...}` line, at most once every `Api_IntervalSeconds`. A reading that changes with every video frame doesn't flood the browser.
4. Every 15 seconds `on_ping()` writes a comment line, so proxies don't close a quiet stream. A browser that has gone away makes the write fail, and `write_to_streams()` forgets it.

On the settings page, the API's section has a box that `EventSource` fills in: open the page, and the values change by themselves.

## How it connects

It is a **sink**: it gets every message on the main thread, like the panel and MQTT, and only stores the newest of each. Its web server runs on the same main loop, so `latest_` needs no lock: nothing else touches it.

The manifest gets the `reverseProxy` entry, with `"access": "admin"`. The port, 2306, is fixed in the manifest and in `rest_api.cpp`. Two apps on one camera can't listen on the same port, so it is one more than IoT lesson 5's 2305: both apps can run side by side. If another app already uses 2306, the app stops with `Could not listen on 127.0.0.1:2306`.

## Try it

```sh
./build.sh && cam.sh install build/*.eap && cam.sh start {{appName}}
curl --anyauth -u "$CAM_USER:$CAM_PASS" "http://$CAM/local/{{appName}}/api/status"
curl -N --anyauth -u "$CAM_USER:$CAM_PASS" "http://$CAM/local/{{appName}}/api/events"
```

The first `curl` prints the status once. The second (`-N`: show each line as it comes) keeps printing a `data:` line whenever something changes; stop it with Ctrl+C.
