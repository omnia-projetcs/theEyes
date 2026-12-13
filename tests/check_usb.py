"""Opt-in live test. Run only on an idle Bob with --panel and without other audio clients."""

import json
import math
import struct
import subprocess
from threading import Thread
import time
from urllib.request import urlopen


def status():
    with urlopen("http://127.0.0.1:8765/api/status", timeout=2) as response:
        return json.load(response)["status"]


def wait_for(predicate, seconds=4):
    until = time.monotonic() + seconds
    while time.monotonic() < until:
        if predicate(status()):
            return
        time.sleep(0.06)
    raise RuntimeError("Unexpected USB audio state or timeout")


def main():
    before = status()
    if not before["online"] or before["microphone"] or before["speaker"]:
        raise RuntimeError("Bob must be connected and idle")
    args = ["--raw", "--properties", "{node.dont-fallback=true node.dont-move=true}", "--rate", "16000",
            "--channels", "1", "--format", "s16", "-"]
    # A quiet, two-second test tone. The mic client discards all audio.
    tone = b"".join(struct.pack("<h", int(80 * math.sin(2 * math.pi * i * 440 / 16000))) for i in range(32000))
    with subprocess.Popen(["pw-cat", "--record", "--target", "theeyes-microphone", *args],
                          stdout=subprocess.DEVNULL) as reader:
        try:
            wait_for(lambda s: s["microphone"] and s["peak"] > 0)
            with subprocess.Popen(["pw-cat", "--playback", "--target", "theeyes-speaker", *args],
                                  stdin=subprocess.PIPE) as writer:
                sender = Thread(target=writer.communicate, args=(tone,))
                sender.start()
                wait_for(lambda s: s["microphone"] and s["speaker"] and s["peak"] > 0)
                sender.join(timeout=5)
                if writer.poll() != 0:
                    writer.terminate()
                    raise RuntimeError("Playback failed")
            wait_for(lambda s: s["microphone"] and not s["speaker"])
        finally:
            reader.terminate()
    wait_for(lambda s: not s["microphone"] and not s["speaker"])
    print("Both USB streams worked together and returned to idle.")


if __name__ == "__main__":
    main()
