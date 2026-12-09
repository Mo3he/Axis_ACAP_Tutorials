# Exercise: 02-parameters

This is the lesson's app with 6 pieces taken out. Fill in each TODO, then build and install it as in the lesson. The [lesson](../README.md#build-it-yourself) explains each step; the finished code is in [../app](../app).

1. `app/manifest.json`: Declare a third setting, IntervalSeconds: a whole number from 1 to 3600, 10 by default. Add it after Message in paramConfig.
2. `app/Makefile`: Add axparameter to the libraries the app uses.
3. `app/main.c`: Open the app's parameters with ax_parameter_new(APP_NAME, &error) into app.params. If it fails, log the error and return EXIT_FAILURE.
4. `app/main.c`: Read the setting called name with ax_parameter_get() and return its value. If that fails, log a warning, free the error and return g_strdup("").
5. `app/main.c`: Call ax_parameter_register_callback() for Enabled, Message and IntervalSeconds, so on_param_changed runs when one changes.
6. `app/main.c`: Run apply_settings() on the main loop 300 ms from now with g_timeout_add(), only once even if several settings change: use the apply_pending flag.

This folder is generated from the lesson by `tools/exercises.mjs`; change the lesson and `exercise.json`, not these files.
