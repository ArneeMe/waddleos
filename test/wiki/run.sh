#!/usr/bin/env bash
# The ZIM reader against a ZIM file made with libzim (installed with pip if missing).
set -euo pipefail
cd "$(dirname "$0")/../.."
out=build/wiki
mkdir -p "$out"
python3 -c "import libzim" 2>/dev/null || python3 -m pip install -q libzim
[ -f "$out/test.zim" ] || python3 test/wiki/make_zim.py "$out/test.zim" >/dev/null
gcc -O1 -c -w -DZSTD_DISABLE_ASM=1 lib/zstd/src/zstddeclib.c -o "$out/zstd.o"
g++ -std=gnu++2a -O1 -g -w -Itest/sim/stubs -Isrc -Ilib/zstd/src \
  test/wiki/zim_test.cpp src/apps/wiki/Zim.cpp src/apps/wiki/HtmlText.cpp "$out/zstd.o" -o "$out/zim_test"
"$out/zim_test" "$out"
