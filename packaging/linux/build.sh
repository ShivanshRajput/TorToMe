#!/bin/sh
# Builds the .deb or .rpm inside a container of the target system:
#   docker run --rm -v "$PWD:/src" -w /src ubuntu:24.04 sh packaging/linux/build.sh dist/name.deb
set -eu
out="$1"
case "$out" in
    *.deb)
        type=DEB
        export DEBIAN_FRONTEND=noninteractive
        apt-get update -q
        apt-get install -y -q --no-install-recommends build-essential file cmake pkg-config \
            libboost-program-options-dev libtorrent-rasterbar-dev ;;
    *.rpm)
        type=RPM
        dnf install -y -q gcc-c++ cmake pkgconf rpm-build boost-devel rb_libtorrent-devel ;;
    *) echo "Unknown package type: $out" >&2; exit 1 ;;
esac
cmake -S . -B /tmp/build -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/build -j"$(nproc)"
cpack -G "$type" --config /tmp/build/CPackConfig.cmake -B /tmp/dist
mkdir -p "$(dirname "$out")"
mv /tmp/dist/*."${out##*.}" "$out"
