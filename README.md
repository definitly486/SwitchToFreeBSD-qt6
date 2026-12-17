# SwitchToFreeBSD-qt6

Qt 6 desktop application intended to run **inside the Linux VM** and control a **remote FreeBSD host** over SSH.

## How it works

1. The GUI runs on Linux and connects to the FreeBSD host with OpenSSH.
2. It reads the distribution directories from `/ntfs-2TB/vm` on the FreeBSD host.
3. Before each operation, it copies the bundled `scripts/switch_vm` to `/tmp/SwitchToFreeBSD-switch_vm` on the host using SCP.
4. It executes that script remotely on FreeBSD:
   - `switch_vm on <distribution>`
   - `switch_vm off`

The script is not executed locally on Linux. Its logic is bundled as supplied.

## Linux requirements

- Qt 6 Widgets development package
- CMake, Ninja or Make, and a C++17 compiler
- OpenSSH client (`ssh` and `scp`)

Ubuntu/Debian example:

```sh
sudo apt update
sudo apt install build-essential cmake ninja-build qt6-base-dev openssh-client
```

## Build

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
sudo cmake --install build
```

## SSH setup

Use SSH public-key authentication from the Linux VM to the FreeBSD host. Test it first:

```sh
ssh user@FREEBSD_HOST
```

In the application, enter the host, SSH user, port, and optionally the private-key path. Check **Подключаюсь как root** when the SSH account is root.

For a non-root SSH account, configure passwordless sudo for the exact remote script invocation (the application uses `sudo -n`); alternatively connect directly as root. The app deliberately does not collect or store SSH passwords.

On first connection, OpenSSH will accept and save the host key using `StrictHostKeyChecking=accept-new`.

## GitHub Actions

The workflow builds the Linux Qt 6 application and uploads a tar.gz artifact. The app controls FreeBSD remotely; it is not a FreeBSD-native GUI.
