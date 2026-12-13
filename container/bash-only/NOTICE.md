# Third-party notices

The embedded `/bin/bash` is GNU Bash 5.3, statically linked from the official
GNU source archive:

- Source: <https://ftp.gnu.org/gnu/bash/bash-5.3.tar.gz>
- SHA-256: `0d5cd86965f869a26cf64f4b71be7b96f90a3ba8b3d74e27e8e9d9d5550f31ba`
- License: GNU GPL, version 3 or (at your option) any later version.

The image build recipe and exact source version are in `Dockerfile`. The
embedded archive files are built by `.github/workflows/bash-only-image.yml`.
GNU Bash is a separate work from this repository and remains under its own
license.
