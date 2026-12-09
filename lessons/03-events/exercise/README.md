# Exercise: 03-events

This is the lesson's app with 6 pieces taken out. Fill in each TODO, then build and install it as in the lesson. The [lesson](../README.md#build-it-yourself) explains each step; the finished code is in [../app](../app).

1. `app/Makefile`: Add axevent to the libraries the app uses.
2. `app/main.c`: Add the event's own name as topic2 in the tnsaxis namespace, like topic1 above, with label as its nice name.
3. `app/main.c`: Declare the stateful Switch event: new_topic("Switch", "Switch"), a bool field active (FALSE to start) marked as data, then declare() it as not stateless into app.switch_id.
4. `app/main.c`: Declare the stateless Heartbeat event the same way, with an int field count (0 to start) marked as data, into app.heartbeat_id.
5. `app/main.c`: Make an AXEvent from values with ax_event_new2() and send it with ax_event_handler_send_event(). Log a warning if that fails, then free the event.
6. `app/main.c`: Put active in the set as the bool field active and send it with send(app, app->switch_id, set).

This folder is generated from the lesson by `tools/exercises.mjs`; change the lesson and `exercise.json`, not these files.
