#!/bin/sh
# build-dime.sh PREFIX -- dime, the DXF library, where no package has it (Windows, macOS): the
# commit below, built as a static library into PREFIX.
set -eu
commit=5f51c8ef89c9d5caa916fedef09c849229095231
work=$(mktemp -d)
git clone -q https://github.com/coin3d/dime.git "$work/dime"
git -C "$work/dime" checkout -q --detach "$commit"
cmake -S "$work/dime" -B "$work/build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DDIME_BUILD_SHARED_LIBS=OFF -DCMAKE_INSTALL_PREFIX="$1"
cmake --build "$work/build"
cmake --install "$work/build"
