# Exercise: 04-web-ui

This is the lesson's app with 4 pieces taken out. Fill in each TODO, then build and install it as in the lesson. The [lesson](../README.md#build-it-yourself) explains each step; the finished code is in [../app](../app).

1. `app/manifest.json`: In configuration, add a reverseProxy entry with apiPath `api`, target `http://localhost:2300` and access `admin`, so the camera forwards /local/tut_webui/api/... to the app.
2. `app/main.c`: Listen on 127.0.0.1, port PORT: add that address to the service with g_socket_listener_add_address() (log the error and return EXIT_FAILURE if it fails), connect on_request to the service's incoming signal, and start the service.
3. `app/main.c`: Answer POST .../click: add one to app->clicks and send the status, like GET .../status above.
4. `app/html/index.html`: Fetch "api/" + path with options, throw an Error if the answer isn't ok (say its status), and return the answer's JSON.

This folder is generated from the lesson by `tools/exercises.mjs`; change the lesson and `exercise.json`, not these files.
