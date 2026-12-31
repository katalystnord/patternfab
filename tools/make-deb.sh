#!/bin/sh
# make-deb.sh -- PatternFab's .deb and its source package, from the commit checked
# out (packaging/debian), for Ubuntu 26.04 and newer: the first whose VTK is built
# with Qt 6. Qt, VTK and dime come from the system.
#
# Usage: tools/make-deb.sh [output-dir]     (tools/package-in-docker.sh for a clean system)
set -eu

here=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
out=${1:-"$here/dist/deb"}
mkdir -p "$out"
out=$(CDPATH= cd -- "$out" && pwd)
version=$(sed -n 's/^project(PatternFab VERSION \([0-9.]*\).*/\1/p' "$here/CMakeLists.txt")
build="$here/build-deb"
src="$build/patternfab-$version"

grep -q "^patternfab ($version-" "$here/packaging/debian/changelog" || {
    echo "make-deb: packaging/debian/changelog has no entry for $version" >&2
    exit 1
}
if [ -n "$(git -C "$here" status --porcelain --untracked-files=no)" ]; then
    echo "make-deb: the tree has uncommitted changes; the package is made from HEAD only" >&2
fi

rm -rf "$build"
mkdir -p "$build"
git -C "$here" archive --format=tar --prefix="patternfab-$version/" HEAD | xz -T0 >"$build/patternfab_$version.orig.tar.xz"
tar xJf "$build/patternfab_$version.orig.tar.xz" -C "$build"
cp -a "$here/packaging/debian" "$src/debian"

(cd "$src" && dpkg-buildpackage --no-sign >"$build/build.log" 2>&1) || {
    tail -40 "$build/build.log" >&2
    echo "make-deb: dpkg-buildpackage failed; all of it in $build/build.log" >&2
    exit 1
}
if command -v lintian >/dev/null; then
    lintian --info "$build"/patternfab_"$version"-*.changes >"$build/lintian.log" 2>&1 || true
    echo "lintian: $(grep -c '^E:' "$build/lintian.log") errors, $(grep -c '^W:' "$build/lintian.log") warnings ($build/lintian.log)"
fi
cp "$build"/*.deb "$build"/*.dsc "$build"/*.tar.* "$out/"
ls -l "$out"
