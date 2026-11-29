#!/usr/bin/env bash
# Build TiDB Companion. Output: dist/tidb-companion-<version>.bin + dist/launcher-cover.bin
set -eo pipefail
cd "$(dirname "$0")"
root=$PWD
app=apps/companion
version=$(cat $app/version.txt)
tool_root="${SUGARAT_TOOL_ROOT:-$HOME/.cache/ai-passport-tools}"
export IDF_TOOLS_PATH="$tool_root/espressif"
export IDF_PYTHON_ENV_PATH="$IDF_TOOLS_PATH/python_env/idf5.5_py3.13_env"
export PATH="$IDF_PYTHON_ENV_PATH/bin:$PATH"
source "$tool_root/esp-idf-v5.5.4/export.sh" >/dev/null
xtensa_bins=("$IDF_TOOLS_PATH"/tools/xtensa-esp-elf/*/xtensa-esp-elf/bin)
export PATH="${xtensa_bins[0]}:$PATH"

(cd $app && idf.py -DIDF_TARGET=esp32s3 app)

bin=$app/build/tidb_companion.bin
max=$((0x1e2000))   # app_00 slot (0x1F0000) minus the 56 KiB launcher cover
size=$(stat -f%z "$bin" 2>/dev/null || stat -c%s "$bin")
if (( size > max )); then echo "ERROR: $bin is $size bytes, limit $max" >&2; exit 1; fi
grep -q "\"$version\"" $app/build/esp-idf/sdgoods_launcher/generated/sdgoods_app_info.h \
  || { echo "ERROR: built version does not match version.txt ($version)" >&2; exit 1; }

mkdir -p dist
cp "$bin" "dist/tidb-companion-$version.bin"
"$tool_root/media-venv/bin/python" -I $app/assets/cover.py dist/launcher-cover.bin >/dev/null
echo "OK dist/tidb-companion-$version.bin ($size bytes) + dist/launcher-cover.bin"
