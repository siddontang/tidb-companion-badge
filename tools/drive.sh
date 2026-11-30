#!/usr/bin/env bash
# Wrapper: run tools/drive.py inside the ESP-IDF Python env (has pyserial). See drive.py.
set -eo pipefail
tool_root="${SUGARAT_TOOL_ROOT:-$HOME/.cache/ai-passport-tools}"
exec "$tool_root/espressif/python_env/idf5.5_py3.13_env/bin/python" "$(dirname "$0")/drive.py" "$@"
