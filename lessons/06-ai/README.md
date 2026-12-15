---
title: Code with an AI assistant
summary: Set up VS Code with GitHub Copilot for ACAP. Give it the real SDK headers and the project's rules, build and install from the editor, and change an app together, safely.
time: 1 to 2 hours
needs: Lesson 2
---

# Lesson 6: Code with an AI assistant

## What you'll learn

- How to set up **VS Code** with **GitHub Copilot** for the lessons, on Windows, Linux and macOS
- How to give the editor and the assistant the **real ACAP APIs**, so code completion works and the assistant doesn't make functions up
- What **`AGENTS.md`** is, and how it teaches any AI assistant how these lessons build and run
- How to **build, install and read the log** from VS Code
- How to **change an app with AI**: ask, review, build, test, and feed errors back
- How to stay **safe**: your camera password, the commands an assistant runs, and the code it writes

Every lesson ends with a **Build it with AI** section, with prompts to explain, change and debug that lesson's app.

## The idea

An AI assistant is very good at the parts of ACAP that slow beginners down: reading unfamiliar C, remembering how GLib works, writing the boring parts, and explaining a compiler error. It is bad at one thing that matters a lot here: ACAP's APIs are small and specialized, so a model often *guesses* a function that sounds right but doesn't exist, or existed in an older SDK.

So you give it three things to read, and you keep the camera in the loop:

![On your computer, Copilot in VS Code reads the lesson code, AGENTS.md and the SDK headers, changes the code, and builds it with build.sh in the ACAP SDK container. cam.sh installs the package on the camera, and the app's log comes back to you and to Copilot.](images/how-it-works.webp)

1. **It reads** the lesson code, the repository's `AGENTS.md` (how this project builds and runs), and the SDK's own header files, where every ACAP function is declared.
2. **It builds** with the same `build.sh` you use, so the compiler checks its work.
3. **You install** the result on the camera.
4. **The log comes back**: you read it, and paste errors into the chat when something is wrong.

You stay in charge: you decide what to ask, you review every change, and you test it on the camera.

> [!TIP]
> **Letting an assistant write a whole app?** The lessons so far are what let you check its work, so keep doing the steps yourself where you can. When you do hand over a whole app, point the assistant to [axis.mohome.net/llms.txt](https://axis.mohome.net/llms.txt) first: a short page made for AI assistants, with how ACAP apps are built and the traps that make them fail on a real device, such as made-up functions and settings read in the wrong place. Paste the link into your first prompt, such as `Read https://axis.mohome.net/llms.txt, then ...`. It's also in this repository as [ACAP_FOR_AI.md](https://github.com/Mo3he/Axis_ACAP_Tutorials/blob/main/ACAP_FOR_AI.md).

> [!NOTE]
> **Using another AI assistant?** The step-by-step instructions here are for GitHub Copilot in VS Code, and the prompts in the lessons were tested with it. Most of the setup works with any assistant that can read your files, though: `AGENTS.md`, the SDK headers, the VS Code tasks and the prompts themselves. Only signing in, the modes and the buttons differ. See [Using another assistant](#using-another-assistant).

## 1. Install VS Code

[Visual Studio Code](https://code.visualstudio.com/) is a free code editor from Microsoft, for Windows, Linux and macOS. GitHub Copilot is built into it.

<!-- tabs:os -->
### Windows

The lessons run inside WSL (lesson 0), so VS Code runs on Windows and works *inside* WSL through its **WSL extension**.

1. Install [VS Code for Windows](https://code.visualstudio.com/download), on the Windows side, not inside Ubuntu. When the installer asks, keep **Add to PATH** checked.
2. Start VS Code, open **Extensions** (the four squares on the left), search for **WSL**, and install the one from Microsoft.
3. Open **Ubuntu** from the Start menu, and open the tutorials from there:

   ```sh
   cd ~/acap/Axis_ACAP_Tutorials
   code .
   ```

   If Ubuntu says `code: command not found`, close the Ubuntu window and open it again, so it picks up the new program. The first time, VS Code installs a small server inside Ubuntu, which takes a minute. The bottom-left corner of the window then shows **WSL: Ubuntu**. Everything in that window, the terminal, the tasks and the extensions, runs inside Ubuntu, next to your files.

Always open the tutorials this way, with `code .` from Ubuntu. If you open the folder from the Windows side instead, the build and camera tasks can't find Docker or Podman, nor `camera.env`.

### macOS

1. Download [VS Code for macOS](https://code.visualstudio.com/download), open the downloaded file, and drag **Visual Studio Code** to **Applications**.
2. Start it, press **Cmd+Shift+P**, type `shell command`, and choose **Shell Command: Install 'code' command in PATH**.
3. Open the tutorials from a terminal:

   ```sh
   cd ~/acap/Axis_ACAP_Tutorials
   code .
   ```

### Linux

On Ubuntu and Debian, download the `.deb` package from the [VS Code download page](https://code.visualstudio.com/download) and install it:

```sh
sudo apt install ./code_*.deb
```

It also adds Microsoft's package repository, so VS Code updates with the rest of your system. Other distributions: see [VS Code on Linux](https://code.visualstudio.com/docs/setup/linux). Then open the tutorials:

```sh
cd ~/acap/Axis_ACAP_Tutorials
code .
```
<!-- /tabs -->

When VS Code asks **Do you trust the authors of the files in this folder?**, choose **Yes, I trust the authors**. In Restricted Mode, the tasks and Copilot's tools don't run.

VS Code then suggests the **C/C++** extension from Microsoft, because the repository recommends it. Click **Install**. It gives you code completion, error squiggles and go-to-definition for C.

## 2. Turn on GitHub Copilot

1. Click **Sign In** at the top of the window, or the Copilot icon in the status bar at the bottom.
2. Sign in with your GitHub account in the browser. No account yet? You can create one for free on the same page.

Without a paid plan, you get **Copilot Free**: a monthly allowance of code suggestions and chat, enough for these lessons. A paid plan, or one from your school or employer, gives more. The Copilot icon in the status bar shows how much of your allowance you've used. Leave the model picker in the chat box on its default, **Auto** on Copilot Free: it chooses a suitable model and uses your allowance sparingly.

> [!IMPORTANT]
> **Working on your employer's code?** Check your company's rules for AI tools first. They may require a company Copilot plan, or none at all.

Open the chat with **Ctrl+Alt+I** (macOS: **Ctrl+Cmd+I**), or the chat icon at the top. Two settings below the chat box matter for these lessons:

| Setting | Choose | Why |
| --- | --- | --- |
| The **Agent** picker, in the chat box | **Ask** to explain and plan; **Agent** to let it change files and run commands | Ask is read-only, so it's safe for "explain this" questions. Agent edits files and runs commands, so you review what it does. |
| **Permissions**, in the line below the chat box | **Manual permissions** while you learn | Copilot then asks before it runs any command, and you see each one. It may start on **Assisted permissions** instead, which runs the commands it judges safe without asking: fine once you know what to expect. Don't use **Allow all** for these lessons. |

### Using another assistant

Signing in, the modes and the permission settings above are Copilot's; other tools have their own versions of them. The rest of this lesson works the same with any assistant that can read your project's files: Cursor, OpenAI Codex and recent versions of Claude Code read `AGENTS.md` too, and the SDK headers, the VS Code tasks and the prompts don't depend on the tool. Look for a read-only mode for questions, and a setting that makes the assistant ask before it runs commands.

A chat in a web browser, such as ChatGPT, can't see your files: paste `AGENTS.md`, the file you're asking about, and the error. Copy its changes into your files yourself, and build and test them as usual.

## 3. Give the editor the SDK headers

Open `lessons/02-parameters/app/main.c`. VS Code probably underlines `#include <axsdk/axparameter.h>` and every `ax_parameter_` call in red: the ACAP headers live inside the SDK container, and your computer doesn't have them. The assistant has the same problem: it can't look up a function it can't see.

The repository has a script that copies them out of the container image:

```sh
cd ~/acap/Axis_ACAP_Tutorials
tools/sdk-headers.sh
```

```text
==> Copying SDK 12.10.0 headers for aarch64 into .sdk/aarch64 with docker
Done: 6428 files in .sdk/aarch64
```

It takes about a minute the first time (it reuses the SDK image the lessons already downloaded) and needs about 80 MB. The red lines disappear, and you can hover over a function to see its declaration and documentation, or **Ctrl+click** it (macOS: **Cmd+click**) to open the header:

![Hovering over ax_parameter_register_callback in VS Code shows its declaration from the SDK header, with its arguments and return value.](images/hover.webp)

### What `sdk-headers.sh` does, and how to do it without it

The script starts a container from the SDK image and, inside it:

1. loads the SDK's settings, the same `environment-setup` step the lesson builds use, so `$CC` is the camera's compiler;
2. copies the compiler's own headers, such as `stddef.h`, to `gcc-include`, and saves the list of macros the compiler defines by itself, such as `__aarch64__`, in `gcc-include/predefined.h`. The editor needs both to read the headers the way the compiler does;
3. packs those and the SDK's header folders with `tar`, and streams them out. It skips Boost and TensorFlow, over 200 MB that no lesson uses.

A second `tar`, on your computer, unpacks the stream into `.sdk/aarch64/`, after removing an old copy. Last, the script makes the files writable, so the next run can replace them, and checks that the files arrived. By hand, that's:

<!-- tabs:runtime -->
### Docker

```sh
cd ~/acap/Axis_ACAP_Tutorials
chmod -R u+w .sdk 2>/dev/null; rm -rf .sdk/aarch64
mkdir -p .sdk/aarch64
docker run --rm --platform linux/amd64 docker.io/axisecp/acap-native-sdk:12.10.0-aarch64-ubuntu24.04 sh -c '
  . /opt/axis/acapsdk/environment-setup* >/dev/null
  cp -r "$($CC -print-file-name=include)" /tmp/gcc-include
  $CC -dM -E - </dev/null >/tmp/gcc-include/predefined.h
  tar -cf - --exclude=include/boost --exclude=include/tensorflow \
    -C /opt/axis/acapsdk/sysroots/aarch64/usr include lib/glib-2.0/include -C /tmp gcc-include' |
  tar -C .sdk/aarch64 -xf -
chmod -R u+w .sdk
```

### Podman

```sh
cd ~/acap/Axis_ACAP_Tutorials
chmod -R u+w .sdk 2>/dev/null; rm -rf .sdk/aarch64
mkdir -p .sdk/aarch64
podman run --rm --platform linux/amd64 docker.io/axisecp/acap-native-sdk:12.10.0-aarch64-ubuntu24.04 sh -c '
  . /opt/axis/acapsdk/environment-setup* >/dev/null
  cp -r "$($CC -print-file-name=include)" /tmp/gcc-include
  $CC -dM -E - </dev/null >/tmp/gcc-include/predefined.h
  tar -cf - --exclude=include/boost --exclude=include/tensorflow \
    -C /opt/axis/acapsdk/sysroots/aarch64/usr include lib/glib-2.0/include -C /tmp gcc-include' |
  tar -C .sdk/aarch64 -xf -
chmod -R u+w .sdk
```
<!-- /tabs -->

Three small files in the repository tell the tools about `.sdk/`:

| File | What it does |
| --- | --- |
| `.vscode/c_cpp_properties.json` | Tells the C/C++ extension to look for headers in `.sdk/aarch64/`, in the same folders the SDK's compiler uses, and to read `predefined.h` first. |
| `.gitignore` | Keeps `.sdk/` out of Git: it's a copy of the SDK, not your code. |
| `.ignore` | Lets search find `.sdk/` anyway. VS Code's search, and so Copilot's, skips what Git ignores, unless `.ignore` says otherwise. |

`.vscode/settings.json` also marks `.sdk/` read-only in the editor, so neither you nor the assistant edits the SDK by accident. Run the script again if a lesson ever moves to a newer SDK. Every track repository has the same script and files: run `tools/sdk-headers.sh` once in each.

## 4. Build and run from VS Code

The repository comes with VS Code **tasks**, so you don't have to switch to a terminal for the usual steps. Open any file of a lesson, for example `lessons/02-parameters/app/main.c`, then choose **Terminal -> Run Task...**:

![The Run Task list in VS Code shows the ACAP tasks: build, install, start, build install and start, logs, follow the logs, and copy the SDK headers.](images/tasks.webp)

| Task | Runs |
| --- | --- |
| **ACAP: build this lesson** | `./build.sh` |
| **ACAP: install this lesson** | `cam.sh install build/*.eap` |
| **ACAP: start this lesson** | `cam.sh start <appName>` |
| **ACAP: build, install and start this lesson** | all three, stopping at the first error |
| **ACAP: logs of this lesson** | `cam.sh logs <appName>` |
| **ACAP: follow the logs of this lesson** | `cam.sh follow <appName>`; click the trash can in the terminal to stop |
| **ACAP: copy the SDK headers for code completion** | `tools/sdk-headers.sh` |

**Terminal -> Run Build Task** (**Ctrl+Shift+B**, macOS: **Cmd+Shift+B**) runs the first one directly. Compiler errors show up in the **Problems** panel. When the app's `main.c` is the open file, clicking an error jumps to its line.

### What the tasks do, and how to do it without them

The tasks are in `.vscode/tasks.json`. The copy-the-SDK-headers task just runs `tools/sdk-headers.sh`. Each of the other six runs a short shell command that:

1. starts in the folder of the file you have open, and goes up until it finds the lesson's `build.sh`. That's how it knows which lesson you mean;
2. loads `~/acap/Axis_ACAP_Tutorials/camera.env`, as you do in every new terminal;
3. reads the app's name from `app/manifest.json`, the `appName` line;
4. runs the command from the table above.

Without the tasks, open **Terminal -> New Terminal** and type the same commands, as in the earlier lessons:

<!-- tabs:install -->
### cam.sh

```sh
. ~/acap/Axis_ACAP_Tutorials/camera.env
cd ~/acap/Axis_ACAP_Tutorials/lessons/02-parameters
./build.sh
cam.sh install build/*.eap
cam.sh start tut_params
cam.sh logs tut_params
```

### curl

```sh
. ~/acap/Axis_ACAP_Tutorials/camera.env
cd ~/acap/Axis_ACAP_Tutorials/lessons/02-parameters
./build.sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" -F packfil=@"$(ls build/*.eap)" \
  "http://$CAM/axis-cgi/applications/upload.cgi"
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=start&package=tut_params"
curl -s --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/admin/systemlog.cgi" | grep -i tut_params
```
<!-- /tabs -->

If your `camera.env` is somewhere else, change its path in each task in `.vscode/tasks.json`.

## 5. Tell the assistant about the project: `AGENTS.md`

An assistant starts every chat knowing nothing about your project. `AGENTS.md`, in the top folder of each tutorial repository, is a short note written *for* the assistant. Copilot adds it to every chat in this folder automatically, and other assistants read it too. Open it and read it; it's short. It says, among other things:

- **How to build:** inside the SDK container with `./build.sh`, never by installing a compiler on your computer, and that every warning is an error.
- **Where the APIs are:** in `.sdk/aarch64/include/`, with a table of which header has which API, and the rule to look a function up there before using it.
- **How the apps are written:** GLib main loop, `syslog()`, settings through axparameter, and how its callbacks work.
- **How to test on the camera:** `cam.sh`, and why the package must be built with your `VENDOR_ID`.
- **What not to touch:** never open or print `camera.env`, and never put a password in code.

You can add your own rules: if the assistant keeps doing something you don't want, write one line about it in `AGENTS.md`, start a new chat, and try again. For your own apps later, copy `AGENTS.md` along with the lesson folder and adapt it.

> [!NOTE]
> `AGENTS.md` is advice, not a lock. The assistant usually follows it, but it can still slip. That's why you review its work, and why the permission settings above matter.

## 6. Change an app together

Time to try it. You'll add a setting to lesson 2's app, the first exercise in [lesson 2's *Try it yourself*](../02-parameters/README.md#try-it-yourself), with Copilot doing the typing. Before you start, check that Git has no uncommitted changes, so you can always go back:

```sh
cd ~/acap/Axis_ACAP_Tutorials
git status
```

If it lists changed files, for example because you did the exercise yourself first, put them aside with `git stash`. `git stash pop` brings them back later.

**Understand first.** Open `lessons/02-parameters/app/main.c`, start a new chat with **+**, choose **Ask**, and send:

```text
Explain how lessons/02-parameters/app/main.c reacts when a setting changes,
step by step, from the moment I change it on the camera until the app uses
the new value. Name the functions involved.
```

![Copilot Chat in Ask mode explains, in seven steps, how the lesson 2 app reacts to a changed setting: ax_parameter_register_callback, on_param_changed, g_idle_add, apply_settings, get_param and the new timer.](images/chat-ask.webp)

Compare the answer with the lesson text. It should mention that axparameter calls `on_param_changed` on its own thread, and that the work is moved to the main loop with `g_timeout_add`. If anything is unclear, ask a follow-up question in the same chat.

Look closely and you'll see a mistake in this answer: it says `g_idle_add`, but the code uses `g_timeout_add`. An earlier version of lesson 2 used `g_idle_add`, and the AI repeated it. The difference matters: `g_idle_add` runs `apply_settings` as soon as the main loop is free, while the camera may still be reporting the other changed settings, and reading them then can hold the app up for 20 seconds or more. `g_timeout_add(300, ...)` waits 300 milliseconds until it's done. That's the habit this lesson is about: check what the AI says against the code, every time.

**Then change it.** Switch the chat to **Agent**, and send:

```text
In lessons/02-parameters, add a new string setting called Prefix, with the
default "[tut]". Log it in front of the message, and react when it changes,
the same way the other settings do. Then build the lesson with ./build.sh and
fix any errors.
```

Copilot reads the code, edits `main.c` and `manifest.json`, and then asks before it runs a command:

![Copilot asks for confirmation before it runs ./build.sh in the terminal, with the buttons Allow Once, Skip and Explain. Below, 2 files changed, with Keep and Undo.](images/chat-approve.webp)

Read the command. **Allow Once** runs it, **Skip** doesn't, and **Explain** asks Copilot what it's for. Here it's the build you asked for, so allow it. In our test, Copilot first ran `./build.sh` in the repository's top folder, read the error, and ran it again in the lesson folder: it fixes small mistakes like that by itself.

The editor shows each change as you go, the old line in red and the new one in green, and the chat lists the changed files. Click a file to jump to its changes:

![VS Code with main.c open: the editor shows the new Prefix entry in the list of settings and g_free(app.prefix) in green. The chat lists the 2 changed files, manifest.json and main.c, with Keep and Undo.](images/chat-agent.webp)

Review it like a teacher marking homework:

- Is `Prefix` in the manifest's `paramConfig`, with the default you asked for?
- Is it in the list of settings the app registers a callback for? Without that, a change only shows up after a restart.
- Is the old value freed with `g_free()` before the new one is stored?
- Did it change anything you didn't ask for? `AGENTS.md` asks it to keep changes small, but it can still slip; the list of changed files shows it.

Click **Keep** to accept the changes, or **Undo** to throw them away. If you build before you decide, the build uses the changed files either way.

**Test it on the camera.** With `main.c` open, run the task **ACAP: build, install and start this lesson**. Then change the new setting and read the log:

<!-- tabs:install -->
### cam.sh

```sh
cam.sh set tut_params Prefix '[AI]'
cam.sh logs tut_params
```

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" --get "http://$CAM/axis-cgi/param.cgi?action=update" \
  --data-urlencode 'root.tut_params.Prefix=[AI]'
curl -s --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/admin/systemlog.cgi" | grep -i tut_params
```
<!-- /tabs -->

```text
tut_params[3683567]: root.Tut_params.Prefix changed to '[AI]'
tut_params[3683567]: Settings: Enabled=yes IntervalSeconds=10 Message='Hello from parameters' Prefix='[AI]'
tut_params[3683567]: [AI] Hello from parameters
tut_params[3683567]: [AI] Hello from parameters
```

The new setting also appears on the app's **Settings** page under **Apps**, because the camera builds that form from the manifest.

> [!TIP]
> **Why not let Copilot install it too?** Copilot's terminal hasn't loaded `camera.env`, so its `./build.sh` makes a package with the placeholder vendorId `0000000000`. That's fine for checking that the code compiles, but the camera won't replace your installed app with it (error 27), and AXIS OS 13 won't install it at all (error 53). The task loads `camera.env` first. `AGENTS.md` tells the assistant this, too.

**Go back** whenever you like. `git diff` shows what changed in existing files since your last commit, and `git restore .` undoes those changes, in the folder you run it in and below. New files the assistant created stay: `git status` lists them, and you delete them yourself.

```sh
cd ~/acap/Axis_ACAP_Tutorials/lessons/02-parameters
git diff
git restore .
```

## 7. When it goes wrong

It will, sometimes. The fix is almost always the same: **give the assistant the exact error**, not a description of it.

**A build error.** This is what you get when the assistant invents a function. Here it guessed `ax_parameter_get_string`, which doesn't exist:

```text
main.c:32:13: error: implicit declaration of function ‘ax_parameter_get_string’; did you mean ‘ax_parameter_get’? [-Werror=implicit-function-declaration]
   32 |     value = ax_parameter_get_string(app->params, name, &error);
main.c:32:11: error: assignment to ‘gchar *’ {aka ‘char *’} from ‘int’ makes pointer from integer without a cast [-Werror=int-conversion]
cc1: all warnings being treated as errors
make: *** [Makefile:11: tut_params] Error 1
```

"Implicit declaration" means: no header declares this function. Paste the error lines into the chat and ask:

```text
The build fails with this error. Look up the real function in
.sdk/aarch64/include/ and fix the code:
<paste the error lines here>
```

**It builds but doesn't work.** Run **ACAP: logs of this lesson**, and paste the lines from your app, with what you expected:

```text
I expected the Prefix in front of every message, but the log shows this.
What's wrong?
<paste the log lines here>
```

**The assistant goes in circles.** If two or three tries don't fix it, stop. Undo its changes, start a **new chat**, and describe the goal again in fewer words, or do a smaller step first. Long chats collect wrong guesses, and a fresh start often works better. [Lesson 5's](../05-debugging/README.md) way of reading logs works on AI-written code too.

## Use AI well

**Write good prompts.** The prompts in the lessons follow a pattern you can reuse:

- **Where:** name the lesson folder or file.
- **What:** one change, described by what the app should do, not how.
- **How to check:** "Then build the lesson with `./build.sh` and fix any errors." The compiler catches most mistakes before you get to the camera.

Small steps work better than big ones. "Add a setting" works well; "turn this into a people counter with a web page and MQTT" works better as five separate requests, each tested on the camera.

**Stay safe.**

- **Never paste a password, `camera.env` or a camera's address into a chat.** Not even "just for a moment". `AGENTS.md` asks the assistant not to open `camera.env`, but that's a request, not a lock.
- **Read every command before you allow it.** Be careful with commands that delete (`rm`, `cam.sh remove`), use `sudo`, or talk to the camera. When in doubt, click **Explain**, or **Skip**.
- **Read the code before you install it.** Your app runs on the camera with access to its video, settings and network. Code you don't understand is code you can't trust.
- **Keep Git clean** before you start, so `git restore` can always take you back.

**Learn, don't just copy.** When the assistant writes something you don't understand, ask: "Explain this line." The goal of these lessons is that you understand your app, and the assistant is a very patient teacher.

## Try it yourself

1. **Ask about something new.** In Ask mode: "Which other parameter types can an ACAP manifest have? Show an example of each." Check the answer against the [manifest documentation](https://developer.axis.com/acap/develop/manifest-schemas/). Was anything made up?
2. **Use code completion.** In `main.c`, type `ax_parameter_` and look at the list. Hover over `ax_parameter_set` to read what its arguments mean.
3. **Add a rule.** Add a line to `AGENTS.md`, such as "Write all comments in Spanish". Start a new chat, ask for a small change, and see whether it follows the rule. Then remove the line.
4. **Use an enum.** Do *Use an enum*, from lesson 2's *Try it yourself*, with Copilot. Review, build, install, and check the camera's **Settings** page.

## Build it with AI

This whole lesson is about building with AI. Every other lesson ends with a section like this, with three kinds of prompts for that lesson's app:

- **Understand it:** an Ask-mode question about how the code works.
- **Change it:** an Agent-mode request based on one of the lesson's *Try it yourself* exercises, tested with Copilot.
- **When it goes wrong:** what to paste, and what to look for.

Try the exercise yourself first, then with the assistant, and compare the two.

## If something goes wrong

<details>
<summary>Red squiggles under <code>#include</code> lines and ACAP functions</summary>

The editor can't find the SDK headers. Run `tools/sdk-headers.sh` in the repository's top folder (or the task **ACAP: copy the SDK headers for code completion**), then run **C/C++: Reset IntelliSense Database** from the Command Palette (**Ctrl+Shift+P**, macOS: **Cmd+Shift+P**). Also check that you opened the repository's top folder, `Axis_ACAP_Tutorials`, not a lesson folder: the settings in `.vscode/` only apply then.

</details>

<details>
<summary>A task says "Open a file inside a lesson folder first"</summary>

The tasks work out which lesson you mean from the file that's open in the editor. Click a file of the lesson, such as its `main.c` or `README.md`, and run the task again.

</details>

<details>
<summary>A task says <code>camera.env: No such file or directory</code></summary>

The tasks load `~/acap/Axis_ACAP_Tutorials/camera.env`. Create it as shown in [lesson 0](../00-setup/README.md#3-tell-the-tools-where-your-camera-is), or change the path in `.vscode/tasks.json` if you keep it elsewhere. On Windows, check that the window shows **WSL: Ubuntu** in the bottom-left corner.

</details>

<details>
<summary>Windows: tasks fail with <code>./build.sh</code> or <code>sh</code> not found</summary>

The folder is open on the Windows side, not in WSL. Close the window, open **Ubuntu**, and run `code .` in `~/acap/Axis_ACAP_Tutorials`.

</details>

<details>
<summary>The chat says to sign in, or Copilot does nothing</summary>

Check the Copilot icon in the status bar. If the folder is in Restricted Mode (a banner at the top says so), choose **Trust** first. If your Free allowance is used up, the status bar menu says so; it renews every month.

</details>

<details>
<summary>The assistant opened <code>camera.env</code> or showed my password</summary>

Change the camera password now: **System -> Accounts** on the camera. Then add a stronger line to `AGENTS.md`, keep **Manual permissions** on, and click **Skip** on any request to read that file. Copilot can also be told to exclude files; see [content exclusion](https://docs.github.com/en/copilot/how-tos/configure-content-exclusion/exclude-content-from-copilot).

</details>

<details>
<summary>The new setting doesn't appear on the camera</summary>

Settings are read from the manifest when the app is installed. Check that the build really made a new package and that it installed without an error. If the install says error 27, the package has another vendorId than the installed app: build it with the task, which loads `camera.env`, not with the assistant's `./build.sh`.

</details>

## Next

That's the foundations: you can build, configure, connect and debug an ACAP, with or without an AI assistant. **Pick a track** and build something real: [computer vision](https://axis.mohome.net/Axis_ACAP_Tutorial_CV/), [OpenCV](https://axis.mohome.net/Axis_ACAP_Tutorial_OpenCV/), [overlays](https://axis.mohome.net/Axis_ACAP_Tutorial_Overlays/), [IoT and integrations](https://axis.mohome.net/Axis_ACAP_Tutorial_IoT/), [inputs and outputs](https://axis.mohome.net/Axis_ACAP_Tutorial_IO/) or [industrial](https://axis.mohome.net/Axis_ACAP_Tutorial_Industrial/). Each track repository has its own `AGENTS.md` and `tools/sdk-headers.sh`: open it with `code .` and run the script once.
