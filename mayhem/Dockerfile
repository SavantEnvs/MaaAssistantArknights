# syntax=docker/dockerfile:1.7
#
# Commit image for MaaAssistantArknights (MaaCore). Small form on the org base.
FROM ghcr.io/savantenvs/base:20261023

ARG COMMIT
ARG REPO_URL
ARG SOURCE_DATE_EPOCH
ARG SANITIZER_FLAGS
ARG COVERAGE_FLAGS=
ARG MAYHEM_JOBS=

# MaaCore's build needs two things that are not in this repo's tree:
#  * src/MaaUtils — a git submodule (MaaXYZ/MaaUtils), pinned here to the gitlink commit of the
#    upstream tree (`git ls-tree HEAD src/MaaUtils`).
#  * MaaDeps — upstream's prebuilt dependency bundle (OpenCV, Boost, ONNXRuntime, fastdeploy_ppocr,
#    meojson, the libc++ it was built against), which upstream's tools/maadeps-download.py fetches.
# Both are fetched once, pinned by sha256, into /opt/toolchains/deps/ (SPEC §6.2 item 19); build.sh
# only points CMake at them, so it runs offline. MaaDeps is prebuilt and libc++-based, so MaaCore is
# compiled against its libc++. Its runtime shared objects are also copied to /usr/local/lib/maadeps
# (root-owned, world-readable, outside /opt/toolchains, so every tier — including the ones that lock
# /opt/toolchains — can load them).
USER root
ARG MAAUTILS_COMMIT=f093a19d07db89f2a03bf0ec50c2061a49758783
ARG MAAUTILS_SHA256=fbdfd3e96a669bd6445979001c49dab27f07a8f3072192f9873b69e0c2c4d849
ARG MAADEPS_VER=v2.15.1
ARG MAADEPS_SHA256=4f5512b009c79352d8921f202231eb692f20fca3d581e3539f8e08aafa327ca8
RUN set -eux; \
    d=/opt/toolchains/deps/maadeps-${MAADEPS_VER}; mkdir -p "$d/src"; \
    curl -fsSL -o /tmp/maadeps.tar.xz \
      "https://github.com/MaaAssistantArknights/MaaDeps/releases/download/${MAADEPS_VER}/MaaDeps-x64-linux.tar.xz"; \
    echo "${MAADEPS_SHA256}  /tmp/maadeps.tar.xz" | sha256sum -c -; \
    tar -xJf /tmp/maadeps.tar.xz -C "$d/src"; rm -f /tmp/maadeps.tar.xz; \
    u=/opt/toolchains/deps/maautils-${MAAUTILS_COMMIT}; mkdir -p "$u/src"; \
    curl -fsSL -o /tmp/maautils.tgz "https://github.com/MaaXYZ/MaaUtils/archive/${MAAUTILS_COMMIT}.tar.gz"; \
    echo "${MAAUTILS_SHA256}  /tmp/maautils.tgz" | sha256sum -c -; \
    tar -xzf /tmp/maautils.tgz --strip-components=1 -C "$u/src"; rm -f /tmp/maautils.tgz; \
    ln -s "$d/src" "$u/src/MaaDeps"; \
    ln -sfn "$u" /opt/toolchains/deps/maautils; ln -sfn "$d" /opt/toolchains/deps/maadeps; \
    chmod -R a+rX /opt/toolchains/deps; \
    mkdir -p /usr/local/lib/maadeps; \
    cp -a "$d/src/runtime/maa-x64-linux/." /usr/local/lib/maadeps/; \
    cp -a "$d/src/x-tools/llvm/lib/libc++.so.1" "$d/src/x-tools/llvm/lib/libc++abi.so.1" \
          "$d/src/x-tools/llvm/lib/libunwind.so.1" /usr/local/lib/maadeps/; \
    chmod -R a+rX /usr/local/lib/maadeps; \
    echo /usr/local/lib/maadeps > /etc/ld.so.conf.d/maadeps.conf; ldconfig

USER mayhem
WORKDIR /mayhem
COPY --chown=2000:2000 . /mayhem

RUN if [ -x /opt/mayhem/ccache/prefill ]; then /opt/mayhem/ccache/prefill bash mayhem/build.sh; \
    else bash mayhem/build.sh; fi

RUN if [ -f mayhem/test.sh ]; then bash mayhem/test.sh; else echo "no mayhem/test.sh"; fi

LABEL org.opencontainers.image.source="${REPO_URL}" \
      org.opencontainers.image.revision="${COMMIT}" \
      rlenv.tier="commit" \
      rlenv.source_date_epoch="${SOURCE_DATE_EPOCH}" \
      rlenv.user="mayhem"

USER mayhem
WORKDIR /mayhem
