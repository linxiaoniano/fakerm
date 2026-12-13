# fakerm

Fakerm can "dry run" `sudo rm -rf / --no-preserve-root` command.
It does not delete files, but it does enumerate system directories to imitate
the output. It must be run as root; without root privileges it exits immediately.

## Build

```shell
mkdir -p build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . --config Release
```

Then you can find the binary `./fakerm`.

## Usage

### Directly run

```shell
sudo ./fakerm
```

Then you can see the output like this:

```text
...
rm: cannot remove '/dev/tty46': Device or resource busy
rm: cannot remove '/dev/tty45': Operation not permitted
rm: cannot remove '/dev/tty44': Operation not permitted
...
```

If you Press `Ctrl+C`, it will fall back to a fake shell.
input `wtf` to exit the fake shell.

On macOS, the simulation walks `/dev`, `/System`, `/Library`, `/Applications`,
and `/Users`.

### Dpkg injection

Fakerm can inject itself into a deb package. When the package is installed, it will run automatically.

```shell
apt download xz-utils
./inject-dpkg xz-utils_5.6.2-2_amd64.deb injected-xz-utils_5.6.2-2_amd64.deb
```

Then when you install the package.

```shell
sudo apt install ./injected-xz-utils_5.6.2-2_amd64.deb
```

It will run automatically. It will stop after listing all files in `/dev`, `/sys`, `/proc`, etc.

## License

The Unlicense
