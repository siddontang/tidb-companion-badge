#!/usr/bin/env bash
# Preview the home-screen animation on this Mac: tools/home_preview.sh [out.gif]
set -eo pipefail
cd "$(dirname "$0")/.."
out="${1:-build/home-preview.gif}"
mkdir -p build "$(dirname "$out")"
cc -O2 -std=c11 -Iapps/companion/main tools/home_preview.c apps/companion/main/home.c -lm -o build/home_preview
build/home_preview apps/companion/main > build/home-frames.raw
"${SUGARAT_TOOL_ROOT:-$HOME/.cache/ai-passport-tools}/media-venv/bin/python" -I tools/home_preview.py build/home-frames.raw "$out"
echo "OK $out"
