---
title: Set up your computer and camera
summary: Install Docker or Podman, get the code, allow your own apps on the camera, and check that everything talks to each other.
time: 30 to 60 minutes
---

# Lesson 0: Set up your computer and camera

## What you'll do

- Install a **container runtime** (Docker or Podman). The ACAP build tools run inside a container, so you don't install a compiler on your computer.
- Download the tutorial code.
- Allow your own apps on the camera (and on AXIS OS 13, turn on Developer Mode).
- Run one command that proves your computer can reach the camera.

You do this once. Every later lesson reuses this setup.

> [!NOTE]
> **Why containers?** Axis cameras run Linux on ARM processors. To build programs for them you need a *cross compiler* and the right libraries. Axis ships all of that as a ready-made container image, the **ACAP Native SDK**. Docker or Podman runs that image for you, the same way on every operating system.

## 1. Install Docker or Podman

Pick your operating system, then one of the two runtimes. If you have no preference, use Docker on Windows and macOS, and whatever your Linux distribution ships on Linux.

<!-- tabs:os -->
### Windows

On Windows the tutorials run inside **WSL 2** (Windows Subsystem for Linux), a real Linux environment built into Windows. The build script and camera tools are shell scripts, and they work there exactly as on Linux.

1. Open **PowerShell as administrator** and install WSL with Ubuntu:

   ```powershell
   wsl --install -d Ubuntu
   ```

2. Restart when asked, then open **Ubuntu** from the Start menu and pick a username and password.
3. Install a runtime:
   - **Docker Desktop:** install [Docker Desktop](https://docs.docker.com/desktop/setup/install/windows-install/) and start it. Open **Settings** (the gear icon) **-> WSL integration**, pick **Ubuntu** under **Enable integration with additional distros**, and click **Apply & Restart Engine**. You don't need to sign in to a Docker account. Docker Desktop is free for personal use, education and small businesses; larger companies need a paid subscription.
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

```sh
git clone https://github.com/Mo3he/Axis_ACAP_Tutorials.git
cd Axis_ACAP_Tutorials
```

No Git? Run `sudo apt install -y git` on Linux and WSL, or `xcode-select --install` on macOS.

The folder looks like this:

```text
Axis_ACAP_Tutorials/
├── build.sh            builds a lesson into an installable package
├── tools/cam.sh        installs apps on the camera and reads their logs
└── lessons/
    ├── 01-hello/
    │   ├── Dockerfile  how to build this lesson
    │   └── app/        the app: manifest.json, Makefile, main.c
    ├── 02-parameters/
    └── ...
```

## 3. Allow your own apps on the camera

Apps you build yourself are **unsigned**. Axis devices only accept them when you allow it, and how depends on the AXIS OS version. Find yours on the camera's web page under **System -> About**.

### AXIS OS 11 and 12: allow unsigned apps

1. Open the camera's web page and log in as an administrator.
2. Go to **Apps**.
3. Turn on **Allow unsigned apps**.

![The Apps page toolbar with the Allow unsigned apps switch turned on](images/allow-unsigned.webp)

### AXIS OS 13 and newer: turn on Developer Mode

From AXIS OS 13, every app must be signed, and **unsigned apps can only be installed when Developer Mode is on**. Developer Mode is a small, free app from Axis made for your camera only. It also gives each of your apps an SSH login, which [lesson 5](../05-debugging/README.md) uses for debugging.

1. **Collect two values from the camera:** its **serial number** and its **Owner Authentication Key (OAK)**. The quickest way is the camera tool (set it up in step 4 first):

   ```sh
   tools/cam.sh devmode-info
   ```

   The camera needs direct internet access to return the OAK.

2. **Request the Developer Mode app.** Sign in with a free [My Axis account](https://my.axis.com/) on the [ACAP Developer Mode page](https://www.axis.com/support/acap-developer-mode), enter the serial number and OAK, accept the terms, and download the package. Members of the Axis Technology Integration Partner program use the ACAP Service Portal instead.

3. **Install it** under **Apps -> Add app** on the camera.

4. **Note your vendor ID.** Open `https://<camera address>/developer_mode/index.html`. It shows a `vendorId`. Your apps must use this ID or the camera refuses to install them. The build script sets it for you when you pass `VENDOR_ID`:

   ```sh
   VENDOR_ID=yourid ./build.sh 01-hello
   ```

   To avoid typing it every time, add `export VENDOR_ID=yourid` to your shell profile (`~/.bashrc` or `~/.zshrc`).

> [!WARNING]
> **Removing the Developer Mode app removes all your unsigned apps** from the camera, together with their SSH accounts. Keep the downloaded package somewhere safe and private: it only works on that one camera, and it is tied to your account.

Read more in Axis' [Developer Mode announcement](https://www.axis.com/for-developers/news/acap-developer-mode) and the [Developer Mode guide](https://developer.axis.com/acap/get-started/set-up-developer-environment/set-up-device-advanced/#developer-mode).

## 4. Tell the tools where your camera is

The camera tool, `tools/cam.sh`, reads the camera's address and an admin account from three environment variables. Set them in your terminal:

```sh
export CAM=192.168.0.90       # your camera's IP address
export CAM_USER=root          # an administrator account
export CAM_PASS='your-password'
```

Then ask the camera about itself:

```sh
tools/cam.sh info
```

```text
Brand.ProdFullName=AXIS P3288-LV Dome Camera
Properties.Firmware.Version=12.11.77
Properties.System.Soc=Axis Artpec-9
Properties.System.Architecture=aarch64
Properties.EmbeddedDevelopment.EmbeddedDevelopment=yes
```

Note two of these values:

- **Architecture** (`aarch64` or `armv7hf`). The build script builds `aarch64` unless you tell it otherwise, so on an `armv7hf` camera build with `ARCH=armv7hf ./build.sh ...`.
- **Soc**, the chip. It matters in the computer vision track, where ARTPEC-8 and ARTPEC-9 have a fast AI accelerator.

> [!TIP]
> These variables last until you close the terminal. To keep them, put the three `export` lines in a file such as `~/.camrc` and run `source ~/.camrc` when you start working. Never commit passwords to Git.

## What you should have now

- [ ] `docker run --rm hello-world` or `podman run --rm docker.io/library/hello-world` prints the hello message
- [ ] The tutorial code is on your computer
- [ ] The camera allows your apps (unsigned apps on AXIS OS 12, Developer Mode on AXIS OS 13)
- [ ] `tools/cam.sh info` prints your camera's details

All four done? Go on to [lesson 1](../01-hello/README.md) and build your first app.

## If something goes wrong

<details>
<summary><code>permission denied while trying to connect to the Docker daemon socket</code></summary>

Your user is not in the `docker` group yet. Run `sudo usermod -aG docker "$USER"`, then log out and back in (on WSL: close every Ubuntu window and run `wsl --shutdown` in PowerShell).

</details>

<details>
<summary><code>Cannot connect to Podman</code> on macOS or Windows</summary>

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
<summary><code>tools/cam.sh info</code> prints <code>curl: (22) ... 401</code></summary>

Wrong user name or password, or the account is not an administrator. Check `CAM_USER` and `CAM_PASS`. If the password contains special characters, keep it in single quotes.

</details>

<details>
<summary><code>tools/cam.sh info</code> hangs or prints <code>Could not connect</code></summary>

Your computer can't reach the camera. Check the IP address, and that you can open `http://<camera address>` in a browser.

</details>

<details>
<summary>The camera only allows HTTPS</summary>

Run `export CAM_SCHEME=https`. If the camera uses its default self-signed certificate, also run `export CAM_INSECURE=1` so the tool accepts it. Only do that on a network you trust.

</details>
