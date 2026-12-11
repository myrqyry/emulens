#!/usr/bin/env bash
set -euo pipefail
repo="$(cd "$(dirname "$0")/.." && pwd)"
lens="$(realpath "$1")"; provider="$(realpath "$2")"; provider_data="$(realpath "$3")"; fixture="$(realpath "$4")"
work="$(mktemp -d /tmp/emulens-artwork.XXXXXX)"
echo "Evidence: $work"
g++ -std=c++20 -fPIC -O2 -pthread -I"$fixture" -I/usr/local/include/obs "$repo/tests/test_artwork_optics_gpu.cpp" -o "$work/probe" $(pkg-config --cflags --libs Qt6Widgets x11) -lobs
mkdir "$work/home"
if ! (cd "$work/home"; HOME="$PWD" XDG_CONFIG_HOME="$PWD" LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a timeout 65 "$work/probe" "$lens" "$repo/data" "$provider" "$provider_data") >"$work/result.log" 2>&1; then
 tail -35 "$work/result.log";exit 1
fi
grep -E '^OPTICS_(PALETTE|PIXELS)' "$work/result.log"
