#!/bin/sh
# check-deb.sh PACKAGE.deb -- as a user has it: installed on an Ubuntu 26.04 with nothing else
# on it, both programs run, and it goes away again. The window is photographed.
#
# Usage: tools/check-deb.sh dist/deb/patternfab_*.deb [picture.png]
set -eu
deb=$(realpath "$1"); shot=${2:-"$(dirname "$deb")/window.png"}
name=patternfab-check-$$
docker run -d --rm --name "$name" --memory 3g ubuntu:26.04 sleep 900 >/dev/null
trap 'docker rm -f "$name" >/dev/null' EXIT
docker cp -q "$deb" "$name:/tmp/patternfab.deb"
docker exec -e DEBIAN_FRONTEND=noninteractive "$name" sh -euc '
    apt-get update -qq
    apt-get install -y -qq --no-install-recommends /tmp/patternfab.deb >/tmp/apt.log 2>&1 || { tail -20 /tmp/apt.log; exit 1; }
    patternfab-cli --version
    cd /tmp && patternfab-cli /usr/share/patternfab/examples/sample_pattern.json out >made.txt 2>&1 || { cat made.txt; exit 1; }
    find . -newer apt.log -type f -name "out*" | sort | head
    ldd /usr/bin/patternfab-gui | grep "not found" && exit 1
    apt-get install -y -qq --no-install-recommends xvfb imagemagick x11-apps >/dev/null 2>&1
    export LIBGL_ALWAYS_SOFTWARE=1 QT_QPA_PLATFORM=xcb XDG_RUNTIME_DIR=/tmp
    Xvfb :9 -screen 0 1400x900x24 >/dev/null 2>&1 & sleep 2; export DISPLAY=:9
    patternfab-gui /usr/share/patternfab/examples/sample_pattern.json >gui.log 2>&1 & pid=$!
    sleep 12; kill -0 $pid || { echo "the window closed by itself"; cat gui.log; exit 1; }
    xwd -root -silent >w.xwd; convert w.xwd window.png; kill $pid
    grep -Ei "could not (load|find)|cannot open shared" gui.log && exit 1
    apt-get remove -y -qq patternfab >/dev/null 2>&1; test ! -e /usr/bin/patternfab-gui'
docker cp -q "$name:/tmp/window.png" "$shot"
echo "installs, runs and goes; the window is in $shot"
