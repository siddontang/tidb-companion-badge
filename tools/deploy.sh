#!/usr/bin/env bash
# Wrapper: run tools/deploy.py inside the ESP-IDF Python env. See deploy.py for usage.
set -eo pipefail
tool_root="${SUGARAT_TOOL_ROOT:-$HOME/.cache/ai-passport-tools}"
export IDF_PATH="$tool_root/esp-idf-v5.5.4"
py="$tool_root/espressif/python_env/idf5.5_py3.13_env/bin/python"
exec "$py" "$(dirname "$0")/deploy.py" "$@"
