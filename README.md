# SwitchToFreeBSD-qt6

Qt 6 Widgets GUI for running the existing `switch_vm` script locally on a FreeBSD host.

The application does not reimplement the VM switching logic: it invokes the bundled script through `pkexec` and displays its output.

## Features

- Discovers distributions from `/ntfs-2TB/vm` (directory name is used as the distribution name).
- Starts a selected distribution with `switch_vm on <distribution>`.
- Stops the Linux VM with `switch_vm off`.
- Shows stdout/stderr and asks for confirmation before running commands.

## Requirements on the FreeBSD host

- FreeBSD with Qt 6 Widgets.
- `pkexec`, a configured polkit policy/agent, and the commands used by the original script (`service`, `efivar`, `gsed`, `grep`, `awk`).
- The paths and configuration expected by the original script.

Install build dependencies (package names can vary by FreeBSD release):

```sh
pkg install qt6-base cmake ninja
```

## Build

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
sudo cmake --install build
```

The application installs to `/usr/local/bin/SwitchToFreeBSD`; the script installs to `/usr/local/share/SwitchToFreeBSD/switch_vm`.

## GitHub Actions

`.github/workflows/build.yml` builds a Linux x86_64 CI binary on Ubuntu 24.04 and uploads a tar.gz artifact. This validates the Qt application build; the bundled control script is intended to run on FreeBSD.
