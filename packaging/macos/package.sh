#!/bin/sh
# Makes a macOS download that works without Homebrew, from an app built in ./build:
#   packaging/macos/package.sh dist/name.tar.gz
# Needs: brew install dylibbundler
set -eu
out="$1"
stage="$(mktemp -d)"
trap 'rm -rf "$stage"' EXIT
app="$stage/TorToMe"
mkdir -p "$app/licenses" "$(dirname "$out")"
cp build/tor_to_me README.md LICENCE.md THIRD_PARTY_LICENSES.md "$app"
chmod u+w "$app/tor_to_me"
dylibbundler -cd -of -b -x "$app/tor_to_me" -d "$app/lib" -p "@executable_path/lib" \
    -s "$(brew --prefix)/lib" </dev/null

# Include the licence of every library that is shipped
for lib in "$app"/lib/*.dylib; do
    file="$(find "$(brew --cellar)" -name "$(basename "$lib")" | head -1)"
    keg="$(echo "${file#"$(brew --cellar)/"}" | cut -d/ -f1,2)"
    name="${keg%%/*}"
    case "$name" in
        boost) continue ;; # its full licence is in THIRD_PARTY_LICENSES.md
    esac
    found=
    for l in "$(brew --cellar)/$keg"/LICENSE* "$(brew --cellar)/$keg"/COPYING*; do
        [ -f "$l" ] || continue
        cp "$l" "$app/licenses/$name-$(basename "$l")"
        found=1
    done
    [ -n "$found" ] || { echo "No licence found for $name ($lib)" >&2; exit 1; }
done

# Changed files must be signed again before Apple Silicon will run them
codesign --force --sign - "$app"/lib/*.dylib "$app/tor_to_me"
if otool -L "$app/tor_to_me" "$app"/lib/*.dylib | grep "^[[:space:]]" | grep -vE '@executable_path/lib/|/usr/lib/|/System/'; then
    echo "The app still needs the libraries above" >&2
    exit 1
fi
ls -l "$app" "$app/lib" "$app/licenses"
tar -czf "$out" -C "$stage" TorToMe
