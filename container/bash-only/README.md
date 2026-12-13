# Bash-only scratch image

This is a deliberately incomplete, transparent demo image. Its image filesystem
contains only `/bin/bash` and empty `/dev` and `/proc` mount points. Bash is
compiled statically, so it needs no loader or shared libraries in the image.
Docker supplies the usual `/dev` devices and mounts `/proc` when starting a
container.

The image does not contain `ls`, `cat`, `rm`, package managers, or other
external programs. Bash builtins still work. It starts as UID/GID 65534, not
root. The image is not hidden or presented as a secure sandbox.
At runtime Docker supplies standard `/dev`, `/proc`, and container metadata
mounts; there are no host bind mounts or volumes in the provided run command.

Build on a machine with Docker BuildKit:

```sh
docker build -f container/bash-only/Dockerfile -t bash-only-demo .
```

Run with a read-only root filesystem, no network, no Linux capabilities, and
no host bind mounts:

```sh
docker run --rm -it \
  --network none \
  --read-only \
  --cap-drop ALL \
  --security-opt no-new-privileges \
  --pids-limit 16 \
  --memory 128m \
  --cpus 1 \
  --user 65534:65534 \
  bash-only-demo
```

The GitHub Actions workflow builds amd64 and arm64 variants and uploads each as
a compressed Docker image archive. Load one with `docker load -i <archive>`.

The Bash source archive is fetched from GNU and SHA-256 verified before build.
