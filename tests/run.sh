#!/bin/sh
# Tests on a PC. Needs cc, python3, and libcurl, json-c, zlib and openssl to build with.
set -e
here=$(cd "$(dirname "$0")" && pwd); work=$(mktemp -d); port=${FAKE:-$((20000 + $$ % 20000))}
build() {
    cc -g -Wall -Wextra -Wno-unused-parameter -Wno-deprecated-declarations -fsanitize=address,undefined "$here/$1.c" -I"$here" -I"$here/../include" -I"$here/../app/source" \
       -I"$here/../sysmodule/source" $(pkg-config --cflags --libs libcurl json-c zlib openssl) -o "$work/$1"
}
build test & one=$!; build module & two=$!; wait $one; wait $two
python3 -I "$here/fake.py" "$port" > "$work/fake.txt" 2>&1 & fake=$!
trap 'kill $fake; rm -rf "$work"' EXIT
cd "$work"; mkdir -p sdmc:/config/dockview-go sdmc:/switch/.overlays sdmc:/atmosphere/contents/420000000000D0CD
sleep 1
export FAKE=$port
timeout 60 ./test
timeout 60 ./module
grep -v "^deleted$" fake.txt && exit 1 || true
[ "$(grep -c "^deleted$" fake.txt)" = 1 ]
