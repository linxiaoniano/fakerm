# fakerm

This is a stage-friendly terminal simulation with a small, embedded **in-memory**
Linux-like root filesystem. It does not use `chroot`, inspect host directories,
or execute host commands. All changes made by its shell disappear when it exits.

## Build

```shell
mkdir -p build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . --config Release
```

Then you can find the binary `./build/fakerm`.

The Bash-only Docker image is embedded in the executable as compressed,
architecture-specific archives. On Linux amd64/arm64 with Docker installed,
launch it explicitly with:

```shell
./build/fakerm --docker-bash
```

This mode prints a clear notice, loads the embedded image into Docker's local
image cache, and starts it with no network or host bind mounts, a read-only
rootfs, dropped capabilities, and UID 65534. Docker still supplies standard
runtime mounts such as `/dev`, `/proc`, and container metadata files. It
requires permission to access the Docker daemon; Docker socket access is highly
privileged. Loading may update the fixed local image tag. The executable grows
by roughly 6 MB compressed because it carries both architecture images.

## Usage

### Directly run

```shell
./build/fakerm          # sample dry-run output, then the virtual shell
./build/fakerm --shell  # enter the virtual shell directly
```

The virtual shell starts at `/` as the simulated `root` user. It includes a
small tree under `/bin`, `/etc`, `/home`, `/proc`, `/root`, `/tmp`, `/usr`, and
`/var`. Try commands such as `pwd`, `ls -la /`, `cat /etc/os-release`,
`mkdir -p /tmp/demo`, `touch /tmp/demo/note`, and `find / -name '*.log'`.
The supported commands are printed by `help`; anything else reports “command
not found.” `rm` affects only this temporary in-memory tree.

## macOS build

The same simulation builds on macOS with Xcode Command Line Tools and CMake:

```shell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
./build/fakerm --shell
```

The `.deb` injection utility is a separate legacy feature and is not required
for this simulation. Do not install modified packages on real systems.

## License

The Unlicense
