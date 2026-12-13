# Build a deliberately tiny, transparent Bash-only demo image.
# The final image is scratch: only /bin/bash plus empty /dev and /proc dirs.
FROM ubuntu:24.04 AS bash-build

ARG BASH_VERSION=5.3
ARG BASH_SHA256=0d5cd86965f869a26cf64f4b71be7b96f90a3ba8b3d74e27e8e9d9d5550f31ba

RUN apt-get update \
    && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        build-essential bison ca-certificates curl libncurses-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /tmp/bash-src
RUN curl --fail --location --silent --show-error \
        "https://ftp.gnu.org/gnu/bash/bash-${BASH_VERSION}.tar.gz" \
        --output bash.tar.gz \
    && echo "${BASH_SHA256}  bash.tar.gz" | sha256sum --check --status \
    && tar -xzf bash.tar.gz --strip-components=1 \
    && rm bash.tar.gz

RUN ./configure --enable-static-link --without-bash-malloc --disable-nls \
    && make -j"$(nproc)" \
    && ! readelf -l bash | grep -q 'INTERP' \
    && mkdir -p /rootfs/bin /rootfs/dev /rootfs/proc \
    && install -m 0555 bash /rootfs/bin/bash

FROM scratch

COPY --from=bash-build /rootfs/ /

# Do not run a shell as container root by default.
USER 65534:65534
WORKDIR /
ENV PATH=/bin TERM=xterm
ENTRYPOINT ["/bin/bash", "--noprofile", "--norc", "-i"]
