"""Configure local-session access to Bob's USB serial port on Linux."""

import os
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory


def ensure_usb_access(path):
    if not sys.stdin.isatty() or os.access(path, os.R_OK | os.W_OK):
        return

    device = path.resolve()
    if device.parent != Path("/dev") or not re.fullmatch(r"ttyACM[0-9]+", device.name):
        return
    try:
        output = subprocess.check_output(
            ["udevadm", "info", "--query=property", f"--name={device}"],
            text=True, stderr=subprocess.DEVNULL,
        )
    except (OSError, subprocess.CalledProcessError):
        return

    properties = dict(line.split("=", 1) for line in output.splitlines() if "=" in line)
    serial_number = properties.get("ID_SERIAL_SHORT", "")
    if (properties.get("ID_VENDOR_ID"), properties.get("ID_MODEL_ID")) != ("303a", "1001"):
        return
    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9:_-]{0,63}", serial_number):
        return

    rule_name = f"72-theeyes-bob-{serial_number}.rules"
    rule = (
        'SUBSYSTEM=="tty", KERNEL=="ttyACM[0-9]*", '
        'ATTRS{idVendor}=="303a", ATTRS{idProduct}=="1001", '
        f'ATTRS{{serial}}=="{serial_number}", TAG+="uaccess"\n'
    )
    print(f"Configuration de l’accès USB à Bob ({device}).", flush=True)
    try:
        with TemporaryDirectory(prefix="theeyes-udev-") as directory:
            source = Path(directory) / rule_name
            source.write_text(rule, encoding="ascii")
            subprocess.run(
                ["sudo", "--", "install", "-m", "0644", "--", str(source),
                 f"/etc/udev/rules.d/{rule_name}"],
                check=True,
            )
        subprocess.run(["sudo", "--", "udevadm", "control", "--reload-rules"], check=True)
        subprocess.run([
            "sudo", "--", "udevadm", "trigger", "--action=add", "--settle", "--subsystem-match=tty",
            f"--sysname-match={device.name}", f"--property-match=ID_SERIAL_SHORT={serial_number}",
        ], check=True)
    except (OSError, subprocess.CalledProcessError) as exc:
        raise RuntimeError(
            f"Impossible de configurer l’accès USB à Bob ({device}). "
            "Relance ./start-daemon.sh et autorise sudo."
        ) from exc

    if path.exists() and not os.access(path, os.R_OK | os.W_OK):
        raise RuntimeError(
            f"Accès USB à Bob encore refusé ({device}). "
            "Rebranche Bob et relance ./start-daemon.sh depuis ta session locale."
        )
