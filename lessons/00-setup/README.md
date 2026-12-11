---
title: Set up your computer and camera
summary: Install Docker or Podman, get the code, allow your own apps on the camera, and check that everything talks to each other.
time: 1 to 2 hours
---

# Lesson 0: Set up your computer and camera

## What you'll do

- Install a **container runtime** (Docker or Podman). The ACAP build tools run inside a container, so you don't install a compiler on your computer.
- Download the tutorial code.
- Run one command that proves your computer can reach the camera.
- Allow your own apps on the camera (and on AXIS OS 13, turn on Developer Mode).

You do this once. Every later lesson reuses this setup.

> [!NOTE]
> **Why containers?** Axis devices run Linux on ARM processors. To build programs for them you need a *cross compiler* and the right libraries. Axis ships all of that as a ready-made container image, the **ACAP Native SDK**. Docker or Podman runs that image for you, the same way on every operating system.

![On your computer, Docker or Podman runs the ACAP Native SDK container, and the tutorial code comes from git clone. cam.sh reads the camera's address and login from camera.env and talks to the camera over the network through VAPIX, the camera's HTTP API. On the camera you allow your own apps: Allow unsigned apps on AXIS OS 11 and 12, Developer Mode on AXIS OS 13. From lesson 1 on, the SDK builds the code into an .eap package that cam.sh installs.](images/how-it-works.webp)

## 1. Install Docker or Podman

Both do the same job here, and the lessons work identically with either: every `build.sh` uses whichever one it finds.

| | Docker | Podman |
| --- | --- | --- |
| Best known for | The most widely used; most guides online assume it | A drop-in replacement: the same commands, `podman` instead of `docker` |
| How it runs | A background service that runs the containers | No background service; each command runs on its own, as your user |
| Cost | Docker Desktop (Windows, macOS) is free for personal use, education and small businesses, paid for larger companies. Docker Engine on Linux, and inside WSL on Windows, is free. | Free and open source everywhere |
| On Windows and macOS | Docker Desktop, with a graphical app | Inside WSL (Windows) or a small virtual machine (macOS), from the command line |

Pick your operating system, then one of the two. If you have no preference, use Docker Desktop on Windows and macOS for personal use, Podman if your company doesn't have a Docker subscription, and whatever your Linux distribution ships on Linux.

<!-- tabs:os -->
### Windows

On Windows the tutorials run inside **WSL 2** (Windows Subsystem for Linux), a real Linux environment built into Windows. The build script and camera tools are shell scripts, and they work there exactly as on Linux.

1. Open **PowerShell as administrator** and install WSL with Ubuntu:

   ```powershell
   wsl --install -d Ubuntu
   ```

2. Restart when asked, then open **Ubuntu** from the Start menu and pick a username and password.
3. Install a runtime:
   - **Docker Desktop:** install [Docker Desktop](https://docs.docker.com/desktop/setup/install/windows-install/) and start it. Open **Settings -> Resources -> WSL integration** (Settings is the gear icon), pick **Ubuntu** under **Enable integration with additional distros**, and click **Apply & Restart Engine**. You don't need to sign in to a Docker account. Docker Desktop is free for personal use, education and small businesses; larger companies need a paid subscription.
   - **Docker Engine inside Ubuntu** (free for everyone): inside the Ubuntu window, run `sudo apt update && sudo apt install -y docker.io docker-buildx`, then `sudo usermod -aG docker "$USER"`. Close the Ubuntu window and open it again so the group change takes effect. Don't combine this with Docker Desktop's WSL integration: pick one.
   - **Podman:** inside the Ubuntu window, run `sudo apt update && sudo apt install -y podman`.
4. From now on, type every command in the **Ubuntu** window, not in PowerShell.

> [!TIP]
> Keep the tutorial files inside the Linux file system (for example `~/acap`), not under `/mnt/c/`. Builds are much faster there.

### macOS

Both runtimes work on Intel and Apple silicon Macs.

- **Docker:** install [Docker Desktop](https://docs.docker.com/desktop/setup/install/mac-install/). On Apple silicon, open **Settings -> General** and make sure **Use Rosetta for x86_64/amd64 emulation** is on.
- **Podman:** install it with [Homebrew](https://brew.sh/) and create the virtual machine Podman runs in:

  ```sh
  brew install podman
  podman machine init --cpus 4 --memory 4096
  podman machine start
  ```

> [!NOTE]
> The ACAP SDK image is built for Intel (x86-64) computers. On Apple silicon, Docker and Podman run it through emulation. It works fine, but the first build of each lesson takes a few minutes. Later builds reuse the cache and are quick.

### Linux

Install from your distribution's packages. On Ubuntu and Debian:

- **Docker:**

  ```sh
  sudo apt update && sudo apt install -y docker.io docker-buildx
  sudo usermod -aG docker "$USER"
  ```

  Log out and back in so the group change takes effect.

- **Podman:**

  ```sh
  sudo apt update && sudo apt install -y podman
  ```

For other distributions, see the [Docker](https://docs.docker.com/engine/install/) or [Podman](https://podman.io/docs/installation) install guides.
<!-- /tabs -->

Check that the runtime works:

<!-- tabs:runtime -->
### Docker

```sh
docker run --rm hello-world
```

### Podman

```sh
podman run --rm docker.io/library/hello-world
```
<!-- /tabs -->

You should see a "Hello from Docker!" message (Podman prints the same text).

## 2. Get the tutorial code

The lessons use a folder called `acap` in your home folder for all the tutorial code:

```sh
mkdir -p ~/acap
cd ~/acap
git clone https://github.com/Mo3he/Axis_ACAP_Tutorials.git
cd Axis_ACAP_Tutorials
```

No Git? Run `sudo apt install -y git` on Linux and WSL, or `xcode-select --install` on macOS.

The folder looks like this:

```tree
Axis_ACAP_Tutorials/
├── tools/
│   └── cam.sh          installs apps on the camera and reads their logs
└── lessons/
    ├── 01-hello/       one lesson = one complete app
    │   ├── README.md   the lesson text
    │   ├── build.sh    builds the app
    │   ├── Dockerfile  the build recipe build.sh uses
    │   └── app/        the app itself: manifest.json, LICENSE, Makefile, main.c
    ├── 02-parameters/
    └── ...
```

Each lesson folder is complete on its own. When you want to start your own app later, copy a lesson folder and change it.

## 3. Tell the tools where your camera is

The camera tool, `cam.sh`, reads the camera's address and an admin account from environment variables. Keep them in a small file called `camera.env` in the `Axis_ACAP_Tutorials` folder, so you can load them in any terminal. Create it with your editor, or paste this and change the first four lines:

```sh
cat > camera.env << 'END'
export CAM=192.168.0.90           # your camera's IP address
export CAM_USER=root              # an administrator account
export CAM_PASS='your-password'
export VENDOR='Your Name'         # your name or company, shown as the app's maker
export PATH="$HOME/acap/Axis_ACAP_Tutorials/tools:$PATH"   # so cam.sh works from any folder
# export CAM_SCHEME=https         # AXIS OS 13: remove the # on these two lines
# export CAM_INSECURE=1           # accept the camera's self-signed certificate
END
```

> [!IMPORTANT]
> Cameras with **AXIS OS 13** only accept HTTPS when they are new or reset, until someone turns HTTP on. For those, remove the `#` at the start of the last two lines. `CAM_INSECURE=1` makes the tools accept the camera's own self-signed certificate: fine on your own network, not on one you don't trust.

Then load it:

```sh
. ~/acap/Axis_ACAP_Tutorials/camera.env
```

The `.` (a dot, then a space) runs the file in your current terminal, so the settings it makes stay there. Bash and zsh also call it `source`.

`camera.env` is listed in `.gitignore`, so your password never ends up in Git. Each time you open a new terminal, load it again, from any folder:

```sh
. ~/acap/Axis_ACAP_Tutorials/camera.env
```

If you cloned the code somewhere else, change `~/acap` in the two load commands, and `$HOME/acap` in the `PATH` line of `camera.env`.

Now ask the camera about itself:

<!-- tabs:install -->
### cam.sh

```sh
cam.sh info
```

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/param.cgi?action=list&group=Brand.ProdFullName,Properties.Firmware.Version,\
Properties.System.Soc,Properties.System.Architecture,Properties.EmbeddedDevelopment.EmbeddedDevelopment"
```
<!-- /tabs -->

```text
$ curl -sS --fail --anyauth -u 'root:****' 'http://192.168.0.90/axis-cgi/param.cgi?action=list&group=Brand.ProdFullName,Properties.Firmware.Version,Properties.System.Soc,Properties.System.Architecture,Properties.EmbeddedDevelopment.EmbeddedDevelopment'
Brand.ProdFullName=AXIS P3288-LV Dome Camera
Properties.Firmware.Version=12.11.77
Properties.System.Soc=Axis Artpec-9
Properties.System.Architecture=aarch64
Properties.EmbeddedDevelopment.EmbeddedDevelopment=yes
```

The first line is the request `cam.sh` sent. `cam.sh` is a thin wrapper around `curl` and **VAPIX**, the camera's HTTP API: it prints every request before it runs it, with the password hidden, so you always see what really happens. You can run any of them yourself with your password in place of `****`. [Lesson 1](../01-hello/README.md) lists them all, under *What cam.sh runs*.

On an HTTPS-only camera, change `http://` to `https://` in the curl commands on these pages, and add `-k` to accept the self-signed certificate. `cam.sh` does this for you once `camera.env` has the two HTTPS lines.

`EmbeddedDevelopment=yes` means the device can run ACAP apps at all. Note two more of these values:

- **Architecture** (`aarch64` or `armv7hf`). The lessons build for `aarch64` unless you tell them otherwise. On an `armv7hf` camera, add `export ARCH=armv7hf` to `camera.env`.
- **Soc**, the chip. The lessons need an ARTPEC-7, -8 or -9; cameras with an Ambarella CV25 or CV75 chip don't work with every lesson.

## 4. Allow your own apps on the camera

The lessons work on **AXIS OS 11.11 up to 13**, and are tested on AXIS OS 11.11, 12.11 and 13.0. On AXIS OS 11, the overlays track uses the legacy version of each lesson. Older versions may work, but the lessons don't cover them.

Apps you build yourself are **unsigned**. Axis devices only accept them when you allow it, and how depends on the AXIS OS version: `Properties.Firmware.Version` in the `cam.sh info` output above (or **System -> About** on the camera's web page).

### AXIS OS 11 and 12: allow unsigned apps

1. Open the camera's web page and log in as an administrator.
2. Go to **Apps**.
3. Turn on **Allow unsigned apps**.

![The Apps page toolbar with the Allow unsigned apps switch turned on](images/allow-unsigned.webp)

> [!WARNING]
> **Before you upgrade this camera to AXIS OS 13**, remove the lesson apps you built, or install Developer Mode (below) and reinstall them built with your `VENDOR_ID`. Otherwise the upgrade is rolled back to the version you had.

Or from the command line:

<!-- tabs:install -->
### cam.sh

```sh
cam.sh allow-unsigned
```

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/config.cgi?action=set&name=AllowUnsigned&value=true"
```
<!-- /tabs -->

### AXIS OS 13 and newer: turn on Developer Mode

From AXIS OS 13, every app must be signed, and **unsigned apps can only be installed when Developer Mode is on**. Developer Mode is a small, free app from Axis made for your camera only. It also gives each of your apps an SSH login, which [lesson 5](../05-debugging/README.md) uses for debugging.

1. **Collect two values from the camera:** its **serial number** and its **Owner Authentication Key (OAK)**. The quickest way is the camera tool from step 3:

   ```sh
   cam.sh devmode-info
   ```

   The camera needs direct internet access to return the OAK. `devmode-info` sends two requests, which you can also run yourself:

   ```sh
   # The serial number, from the parameter list
   curl --anyauth -u "$CAM_USER:$CAM_PASS" \
     "http://$CAM/axis-cgi/param.cgi?action=list&group=Properties.System.SerialNumber"
   # The OAK, from a JSON API
   curl --anyauth -u "$CAM_USER:$CAM_PASS" -H 'Content-Type: application/json' \
     -d '{"apiVersion":"1.0","method":"getOAK"}' "http://$CAM/axis-cgi/oak.cgi"
   ```

2. **Request the Developer Mode app.** Sign in with a free [My Axis account](https://my.axis.com/) on the [ACAP Developer Mode page](https://www.axis.com/support/acap-developer-mode), enter the serial number and OAK, accept the terms, and download the package. Members of the Axis Technology Integration Partner program use the ACAP Service Portal instead.

3. **Install it** under **Apps -> Add app** on the camera.

4. **Note your vendor ID and vendor name.** Open the Developer Mode app's page, `https://<camera address>/local/developer_mode/index.html`. It shows your `vendorId`, ten letters and digits, in the sentence "…for unsigned applications for the vendor with ID…". The `vendor` name is your name or company, exactly as registered in your Axis account. Your apps must carry both:

   - The camera only installs unsigned apps whose `vendorId` matches the Developer Mode app.
   - When you later have an app signed by Axis, the signing service checks that **both** the `vendor` name and the `vendorId` match your Axis account.

   The lesson apps have placeholders (`Your name` and `0000000000`). Every lesson's `build.sh` replaces them with yours when `VENDOR` and `VENDOR_ID` are set. In your `camera.env` from step 3, change the `VENDOR` line and add `VENDOR_ID`:

   ```sh
   export VENDOR='Your Company'   # vendor name, exactly as in your Axis account
   export VENDOR_ID=0123abcdef    # vendorId, from the Developer Mode page
   ```

   Then load the file again: `. ~/acap/Axis_ACAP_Tutorials/camera.env`.

   If you already installed lesson apps with other vendor details, remove them first: the camera won't replace an app with one from another vendor (it reports `Error: 27`).

> [!WARNING]
> **Removing the Developer Mode app removes all your unsigned apps** from the camera, together with their SSH accounts. Keep the downloaded package somewhere safe and private: it only works on that one camera, and it is tied to your account.

Read more in Axis's [Developer Mode announcement](https://www.axis.com/for-developers/news/acap-developer-mode) and the [Developer Mode guide](https://developer.axis.com/acap/get-started/set-up-developer-environment/set-up-device-advanced/#developer-mode).

## What you should have now

- [ ] `docker run --rm hello-world` or `podman run --rm docker.io/library/hello-world` prints the hello message
- [ ] The tutorial code is on your computer
- [ ] `cam.sh info` prints your camera's details
- [ ] The camera allows your apps (unsigned apps on AXIS OS 11 and 12, Developer Mode on AXIS OS 13)

All four done? Go on to [lesson 1](../01-hello/README.md) and build your first app.

## Build it with AI

You'll set up an AI assistant in VS Code in [lesson 6](../06-ai/README.md). Until then, any AI chat, such as Copilot Chat on github.com, can already help with setup problems. Say what you were doing, on which system, and paste the exact error:

```text
I'm setting up the Axis ACAP tutorials on Windows 11, with WSL 2 (Ubuntu) and Docker Desktop.
Running ./build.sh in lessons/01-hello prints this error. What does it mean, and how do I fix it?
<paste the error here>
```

- Name your operating system and runtime, Docker or Podman. The fix often depends on them.
- **Never paste `camera.env` or your camera password.** If the camera's address or password appears in the output, replace it with a placeholder first.
- Read a suggested command before you run it, especially anything with `sudo` or `rm`, or that changes the firewall.

## If something goes wrong

<details>
<summary><code>permission denied while trying to connect to the Docker daemon socket</code></summary>

Your user is not in the `docker` group yet. Run `sudo usermod -aG docker "$USER"`, then log out and back in (on WSL: close every Ubuntu window and run `wsl --shutdown` in PowerShell).

</details>

<details>
<summary><code>/usr/bin/env: 'sh\r': No such file or directory</code></summary>

The code was cloned with Windows line endings, which happens when you clone it with Git for Windows instead of inside Ubuntu. Delete the folder and clone it again from the Ubuntu window, as in step 2.

</details>

<details>
<summary><code>Cannot connect to Podman</code> on macOS</summary>

The Podman virtual machine is not running. Start it with `podman machine start`.

</details>

<details>
<summary>Podman asks which registry to use for an image</summary>

Always use full image names, such as `docker.io/library/hello-world`. The tutorial Dockerfiles already do.

</details>

<details>
<summary><code>Clock skew detected</code> or <code>modification time ... in the future</code> during a build</summary>

The clock of the Podman or Docker virtual machine has drifted, usually after your computer slept. The build still works. To fix the clock, restart the virtual machine: `podman machine stop && podman machine start`, or restart Docker Desktop.

</details>

<details>
<summary><code>cam.sh info</code> prints <code>curl: (22) ... 401</code></summary>

Wrong user name or password, or the account is not an administrator. Check `CAM_USER` and `CAM_PASS`. If the password contains special characters, keep it in single quotes.

</details>

<details>
<summary><code>cam.sh info</code> hangs or prints <code>Could not connect</code></summary>

Your computer can't reach the camera. Check the IP address, and that you can open `https://<camera address>` in a browser. If HTTPS works but `cam.sh` doesn't, the camera probably only allows HTTPS: see the next entry.

</details>

<details>
<summary>The camera only allows HTTPS</summary>

This is the default on AXIS OS 13. Remove the `#` from the `CAM_SCHEME=https` and `CAM_INSECURE=1` lines in `camera.env` (step 3), and load it again. `CAM_INSECURE=1` accepts the camera's default self-signed certificate; only use it on a network you trust.

</details>
