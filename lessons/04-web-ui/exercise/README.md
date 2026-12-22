# Exercise: 04-web-ui

This is the lesson's app with 4 pieces taken out. Fill in each TODO, then build and install it as in the lesson. The [lesson](../README.md#build-it-yourself) explains each step; the finished code is in [../app](../app).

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

To compare your files with the lesson's, run `./check.sh` in this folder. It shows only the lines that differ.

This folder is generated from the lesson by `tools/exercises.mjs`; change the lesson and `exercise.json`, not these files.
