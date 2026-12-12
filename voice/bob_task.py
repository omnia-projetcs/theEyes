"""Publish the state of a command explicitly run by the local user."""

import argparse
from pathlib import Path
import subprocess
import time

from companion import save_json


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ai", action="store_true")
    parser.add_argument("--runtime", type=Path, default=Path(__file__).resolve().parents[1] / ".runtime/voice")
    parser.add_argument("command", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.command[1:] if args.command[:1] == ["--"] else args.command
    if not command:
        parser.error("Indique une commande à exécuter.")

    def show(face):
        save_json(args.runtime / "task.json", {"time": time.time(), "face": face})

    show("think" if args.ai else "work")
    result = 1
    try:
        result = subprocess.call(command)
    finally:
        show("success" if result == 0 else "worried")
    return result if result >= 0 else 128 - result


if __name__ == "__main__":
    raise SystemExit(main())
