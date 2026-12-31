#!/bin/sh
# package-in-docker.sh -- tools/make-deb.sh on a clean Ubuntu 26.04, so that nothing of this
# computer's gets into the package. The result is in dist/deb.
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
docker build -q -t patternfab-deb:26.04 - >/dev/null <<'D'
FROM ubuntu:26.04
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
    git xz-utils dpkg-dev debhelper lintian build-essential cmake ninja-build qt6-base-dev qt6-svg-dev \
    libvtk9-dev libvtk9-qt-dev libgl-dev libdime-dev nlohmann-json3-dev >/dev/null
D
docker run --rm --memory 10g --cpus 8 --user "$(id -u):$(id -g)" -e HOME=/tmp -e DEB_BUILD_OPTIONS=parallel=8 \
    -e GIT_CONFIG_COUNT=1 -e GIT_CONFIG_KEY_0=safe.directory -e GIT_CONFIG_VALUE_0='*' \
    -v "$here:$here" -w "$here" patternfab-deb:26.04 tools/make-deb.sh
