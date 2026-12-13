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
