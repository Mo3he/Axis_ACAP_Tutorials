# Exercise: 02-parameters

This is the lesson's app with 6 pieces taken out. Fill in each TODO, then build and install it as in the lesson. The [lesson](../README.md#build-it-yourself) explains each step; the finished code is in [../app](../app).

1. `app/manifest.json`: Declare a third setting, IntervalSeconds: a whole number from 1 to 3600, 10 by default. Add it after Message in paramConfig.

   <details><summary>Hint</summary>

   Copy the Message line and change it. The type for a whole number with limits is like `int:min=1;max=3600`. Mind the comma between entries: JSON allows none after the last one.

   </details>

2. `app/Makefile`: Add axparameter to the libraries the app uses.

   <details><summary>Hint</summary>

   PKGS lists the pkg-config names of the libraries; the parameter library's is `axparameter`.

   </details>

3. `app/main.c`: Open the app's parameters with ax_parameter_new(APP_NAME, &error) into app.params. If it fails, log the error and return EXIT_FAILURE.

   <details><summary>Hint</summary>

   ax_parameter_new() returns NULL when it fails, and fills in error. Check it like any call that can fail: log error->message, then return EXIT_FAILURE, which ends the app.

   </details>

4. `app/main.c`: Read the setting called name with ax_parameter_get() and return its value. If that fails, log a warning, free the error and return g_strdup("").

   <details><summary>Hint</summary>

   ax_parameter_get() returns FALSE on failure; on success value holds a new string that the caller frees. Use name in the warning, so the log says which setting failed.

   </details>

5. `app/main.c`: Call ax_parameter_register_callback() for Enabled, Message and IntervalSeconds, so on_param_changed runs when one changes. Then keep the first value of each in app.settings, with get_param().

   <details><summary>Hint</summary>

   Keep the three names in an array and loop over it with G_N_ELEMENTS(). Pass &app as the user data, so on_param_changed gets it back. on_param_changed() shows how to keep a value: g_hash_table_replace() with a copy of the name.

   </details>

6. `app/main.c`: Run apply_settings() on the main loop 300 ms from now with g_timeout_add(), only once even if several settings change: use the apply_pending flag.

   <details><summary>Hint</summary>

   g_atomic_int_compare_and_exchange(&app->apply_pending, 0, 1) is TRUE only for the first change; apply_settings() sets the flag back to 0.

   </details>

To compare your files with the lesson's, run `./check.sh` in this folder. It shows only the lines that differ.

This folder is generated from the lesson by `tools/exercises.mjs`; change the lesson and `exercise.json`, not these files.
