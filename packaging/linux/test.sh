#!/bin/sh
# Installs a package on a clean system, which shows any missing dependency, then tries the app:
#   docker run --rm -v "$PWD:/src:ro" -w /src ubuntu:24.04 sh packaging/linux/test.sh dist/name.deb 0.3.0
set -eu
case "$1" in
    *.deb) export DEBIAN_FRONTEND=noninteractive
           apt-get update -q; apt-get install -y -q --no-install-recommends "./$1" ;;
    *.rpm) dnf install -y -q "./$1" ;;
esac
sh packaging/test-app.sh /usr/bin/tor_to_me "$2"

test -f /usr/share/applications/tor_to_me.desktop
test -f /usr/share/icons/hicolor/256x256/apps/tor_to_me.png

# The uninstall script must remove the package too
sh uninstall.sh
test ! -e /usr/bin/tor_to_me
test ! -e /usr/share/applications/tor_to_me.desktop
