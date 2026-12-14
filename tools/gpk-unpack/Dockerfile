# Dedicated GPK unpack image.
#
# Runs the device's aarch64 `gpk-unpack` through qemu-user on an amd64 host.
# gpk-unpack needs GLIBC_2.39 while the base (Ubuntu 22.04) ships 2.35, so the
# build downloads the noble (24.04) arm64 runtime libs from the tuna mirror and
# lays them out as an aarch64 sysroot that qemu -L uses.
#
# Base image is the locally available r36s-wordpet-cross (Ubuntu 22.04 amd64
# with tuna sources + arm64 arch enabled) to avoid a slow registry pull.
#
# Build:
#   docker build -t gpk-unpack:latest d:/Game/R36S/ports/gpk-unpack
#
# Single file:
#   docker run --rm -v <gpk-dir>:/gpk -v <out-dir>:/out gpk-unpack:latest \
#       --input /gpk/龙珠Z.gpk --output /out/龙珠Z
#
# Batch (every *.gpk in a directory):
#   docker run --rm -v <gpk-dir>:/gpk -v <out-dir>:/out gpk-unpack:latest /gpk /out
FROM r36s-wordpet-cross:latest

ENV DEBIAN_FRONTEND=noninteractive

# qemu-user-static runs the aarch64 tool; it comes from the tuna jammy source.
RUN apt-get update \
 && apt-get install -y --no-install-recommends qemu-user-static \
 && rm -rf /var/lib/apt/lists/*

# Build an aarch64 sysroot with glibc 2.39+ from noble, normalised so
# /lib/ld-linux-aarch64.so.1 resolves inside the sysroot (usrmerge layout).
RUN set -e; \
    mkdir -p /opt/gpk/sysroot /tmp/gpkdeb; \
    cd /tmp/gpkdeb; \
    printf 'deb [arch=arm64] http://mirrors.tuna.tsinghua.edu.cn/ubuntu-ports/ noble main universe\ndeb [arch=arm64] http://mirrors.tuna.tsinghua.edu.cn/ubuntu-ports/ noble-updates main universe\n' > noble.list; \
    apt-get update -qq -o Dir::Etc::sourcelist=/tmp/gpkdeb/noble.list -o Dir::Etc::sourceparts=- -o APT::Get::List-Cleanup=0; \
    apt-get download -qq -o Dir::Etc::sourcelist=/tmp/gpkdeb/noble.list -o Dir::Etc::sourceparts=- libc6:arm64 libstdc++6:arm64 libgcc-s1:arm64; \
    for d in *.deb; do dpkg-deb -x "$d" /opt/gpk/sysroot; done; \
    mkdir -p /opt/gpk/sysroot/lib/aarch64-linux-gnu; \
    cp -a /opt/gpk/sysroot/usr/lib/aarch64-linux-gnu/. /opt/gpk/sysroot/lib/aarch64-linux-gnu/; \
    ln -sf aarch64-linux-gnu/ld-linux-aarch64.so.1 /opt/gpk/sysroot/lib/ld-linux-aarch64.so.1; \
    rm -rf /tmp/gpkdeb

COPY gpk-unpack /opt/gpk/gpk-unpack
COPY gpk-verify /opt/gpk/gpk-verify.real
COPY entrypoint.sh /usr/local/bin/gpk-unpack.sh
# gpk-unpack spawns gpk-verify (also aarch64) as a child process. Without host
# binfmt it cannot exec it, so expose gpk-verify as a qemu wrapper script.
RUN chmod +x /opt/gpk/gpk-unpack /opt/gpk/gpk-verify.real /usr/local/bin/gpk-unpack.sh \
 && printf '#!/bin/sh\nexec /usr/bin/qemu-aarch64-static -L /opt/gpk/sysroot /opt/gpk/gpk-verify.real "$@"\n' > /opt/gpk/gpk-verify \
 && chmod +x /opt/gpk/gpk-verify
ENV PATH=/opt/gpk:$PATH

WORKDIR /work
ENTRYPOINT ["/usr/local/bin/gpk-unpack.sh"]
