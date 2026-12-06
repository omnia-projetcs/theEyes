#!/usr/bin/env bash
set -e

project_dir=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
python="$project_dir/.runtime/voice/venv/bin/python"

if [[ ! -x "$python" ]]; then
    printf 'Python du daemon vocal introuvable (%s).\n' "$python" >&2
    exit 1
fi

for library_dir in "$project_dir/.runtime/voice/cuda/nvidia/"*/lib; do
    if [[ -d "$library_dir" ]]; then
        export LD_LIBRARY_PATH="$library_dir${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
    fi
done

exec "$python" -u "$project_dir/voice/theeyes_voice.py" --configure-usb-access "$@"
