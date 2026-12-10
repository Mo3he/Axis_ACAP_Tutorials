# Exercise: 03-events

This is the lesson's app with 6 pieces taken out. Fill in each TODO, then build and install it as in the lesson. The [lesson](../README.md#build-it-yourself) explains each step; the finished code is in [../app](../app).

1. `app/Makefile`: Add axevent to the libraries the app uses.

   <details><summary>Hint</summary>

   The event library's pkg-config name is `axevent`.

   </details>

2. `app/main.c`: Add the event's own name as topic2 in the tnsaxis namespace, like topic1 above, with label as its nice name.

   <details><summary>Hint</summary>

   topic1 above shows both calls: ax_event_key_value_set_add_key_value() for the value and ax_event_key_value_set_add_nice_names() for the label.

   </details>

3. `app/main.c`: Declare the stateful Switch event: new_topic("Switch", "Switch"), a bool field active (FALSE to start) marked as data, then declare() it as not stateless into app.switch_id.

   <details><summary>Hint</summary>

   The field's value is a pointer to a gboolean. ax_event_key_value_set_mark_as_data() makes active the event's data, which is what makes it the state. declare() takes FALSE for "not stateless".

   </details>

4. `app/main.c`: Declare the stateless Heartbeat event the same way, with an int field count (0 to start) marked as data, into app.heartbeat_id.

   <details><summary>Hint</summary>

   The same steps as Switch, with a gint and AX_VALUE_TYPE_INT, and TRUE for stateless. Reuse set: declare() frees the previous one.

   </details>

5. `app/main.c`: Make an AXEvent from values with ax_event_new2() and send it with ax_event_handler_send_event(). Log a warning if that fails, then free the event.

   <details><summary>Hint</summary>

   ax_event_new2() takes the key-value set and a timestamp; NULL means now. ax_event_free() frees the event, sent or not.

   </details>

6. `app/main.c`: Put active in the set as the bool field active and send it with send(app, app->switch_id, set).

   <details><summary>Hint</summary>

   Add the field as in the declaration: a pointer to active, AX_VALUE_TYPE_BOOL. send() frees the set.

   </details>


To compare your files with the lesson's, run `./check.sh` in this folder. It shows only the lines that differ.

This folder is generated from the lesson by `tools/exercises.mjs`; change the lesson and `exercise.json`, not these files.
