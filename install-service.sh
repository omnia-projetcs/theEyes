#!/usr/bin/env bash
# Install the daemon in the same login session as PipeWire and the USB ACL.
set -euo pipefail

project=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
name=theeyes-voice.service
units="${XDG_CONFIG_HOME:-$HOME/.config}/systemd/user"
if [[ ! -x "$project/.runtime/voice/venv/bin/python" || ! -x "$project/start-daemon.sh" ]]; then
    echo "Installe d’abord le service vocal et ses modèles (README.md)." >&2
    exit 1
fi

mkdir -p "$units"
temp=$(mktemp -d "$units/.theeyes.XXXXXXXX")
trap 'unlink "$temp/$name"; rmdir "$temp"' EXIT
# Protect the path from systemd specifier and command argument expansion.
path=${project//%/%%}
path=${path//\\/\\\\}
path=${path//\"/\\\"}
cat > "$temp/$name" <<UNIT
[Unit]
Description=Bob · Assistant vocal et audio USB
Wants=pipewire.service
After=pipewire.service

[Service]
Type=exec
ExecStart="${path//\$/\$\$}/start-daemon.sh" --panel --cpu
Restart=on-failure
RestartSec=5
TimeoutStopSec=20
Environment=OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 PYTHONDONTWRITEBYTECODE=1
CPUQuota=300%
CPUAffinity=0-3

[Install]
WantedBy=default.target
UNIT

systemd-analyze --user verify "$temp/$name"
current=$(systemctl --user show "$name" --property=FragmentPath --value)
if [[ -n "$current" && "$current" != "$units/$name" ]]; then
    echo "Une autre unité existe déjà ($current)." >&2
    exit 1
fi
if ! ln "$temp/$name" "$units/$name" 2>/dev/null && ! cmp -s "$temp/$name" "$units/$name"; then
    echo "Installation impossible. Vérifie $units/$name sans écraser sa configuration." >&2
    exit 1
fi
systemctl --user daemon-reload
systemctl --user enable --now "$name"
systemctl --user is-enabled "$name"
systemctl --user is-active "$name"
