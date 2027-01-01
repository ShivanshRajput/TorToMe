#!/bin/sh
# Checks an installed app: test-app.sh <path to tor_to_me> <expected version>
set -eu
app="$1"
test "$("$app" --version)" = "TorToMe $2"
"$app" --help >/dev/null

# Check a finished download end to end, without using the network
t="$(mktemp -d)"
trap 'rm -rf "$t"' EXIT
mkdir "$t/dl" "$t/home"
i=0
while [ $i -lt 1000 ]; do echo "hello world"; i=$((i + 1)); done > "$t/dl/a.txt"
{
    printf 'd4:infod6:lengthi12000e4:name5:a.txt12:piece lengthi16384e6:pieces20:'
    printf '\041\112\037\114\267\137\327\216\073\220\316\063\131\371\133\201\223\034\365\062' # its SHA-1
    printf '7:privatei1eee'
} > "$t/a.torrent"
HOME="$t/home" "$app" --accept-notice --no-seed --url "$t/a.torrent" --path "$t/dl" > "$t/out.txt" 2>&1 </dev/null ||
    { cat "$t/out.txt"; exit 1; }
grep -q "Download complete" "$t/out.txt" || { cat "$t/out.txt"; exit 1; }
echo "OK: $("$app" --version) works"
