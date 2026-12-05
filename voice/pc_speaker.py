"""Capture the audio sent to Bob's virtual PipeWire output."""

from collections import deque
from contextlib import suppress
import os
import select
import shutil
import signal
import subprocess
from threading import Condition, Event, Thread
import time

import av
import numpy as np


# Reduce acoustic coupling while Bob's microphone and speaker are used together.
PC_DUPLEX_GAIN = 10 ** (-9 / 20)


class PcSpeaker:
    def __init__(self, rate, block_bytes, microphone_in_use=None):
        self.rate = rate
        self.block_bytes = block_bytes
        self.microphone_in_use = microphone_in_use
        pw_cat = shutil.which("pw-cat")
        stdbuf = shutil.which("stdbuf")
        self.command = [pw_cat] if pw_cat else []
        if self.command and stdbuf:
            # Deliver small PipeWire writes immediately instead of waiting for a full stdio buffer.
            self.command = [stdbuf, "-o0", *self.command]
        self.capture = None
        self.reader = None
        self.next_attempt = 0
        self.blocks = deque(maxlen=6)
        self.available = Condition()
        self.stopping = Event()

    def close(self):
        if self.capture is None:
            return
        self.stopping.set()
        # Some stdbuf implementations spawn pw-cat as a child.
        with suppress(ProcessLookupError):
            os.killpg(self.capture.pid, signal.SIGTERM)
        try:
            self.capture.wait(timeout=2)
        except subprocess.TimeoutExpired:
            with suppress(ProcessLookupError):
                os.killpg(self.capture.pid, signal.SIGKILL)
            self.capture.wait()
        self.reader.join()
        self.capture.stdout.close()
        self.capture = None
        self.reader = None
        self.discard()

    def discard(self):
        with self.available:
            self.blocks.clear()

    def start_capture(self):
        if self.capture is not None and self.capture.poll() is None:
            return True
        now = time.monotonic()
        if not self.command or now < self.next_attempt:
            return False
        self.next_attempt = now + 10
        self.close()
        self.stopping.clear()
        properties = ('{media.class=Audio/Sink node.name=theeyes-speaker '
                      'node.description="Bob (USB)" priority.session=1}')
        try:
            self.capture = subprocess.Popen([
                *self.command, "--record", "--raw", "--target", "0", "--rate", str(self.rate),
                "--channels", "1", "--channel-map", "MONO", "--format", "s16", "--latency", "30ms",
                "--properties", properties, "-",
            ], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, start_new_session=True)
        except OSError as exc:
            print(f"Sortie audio de Bob indisponible ({exc}).", flush=True)
            return False
        self.reader = Thread(target=self.capture_blocks, args=(self.capture.stdout,), daemon=True)
        self.reader.start()
        return True

    def capture_blocks(self, stream):
        # A mono IMA block has a four-byte header and two samples per remaining byte.
        pcm_bytes = (1 + (self.block_bytes - 4) * 2) * 2
        pending = bytearray()
        fd = stream.fileno()
        while not self.stopping.is_set():
            if not select.select([fd], [], [], 0.1)[0]:
                continue
            data = os.read(fd, 4096)
            if not data:
                return
            pending.extend(data)
            with self.available:
                # Bound the audio queue while Bob is listening, answering or ringing.
                while len(pending) >= pcm_bytes:
                    self.blocks.append((time.monotonic(), bytes(pending[:pcm_bytes])))
                    del pending[:pcm_bytes]
                    self.available.notify()

    def read(self, timeout=0):
        with self.available:
            self.available.wait_for(lambda: self.blocks, timeout=timeout)
            while self.blocks:
                captured_at, pcm = self.blocks.popleft()
                if time.monotonic() - captured_at < 0.4:
                    return np.frombuffer(pcm, dtype="<i2")
        return None

    @staticmethod
    def audible(samples):
        return samples.max() > 2 or samples.min() < -2

    def take_audible(self):
        if self.start_capture():
            while (samples := self.read()) is not None:
                if self.audible(samples):
                    return samples
        return None

    def packets(self, samples):
        codec = av.CodecContext.create("adpcm_ima_wav", "w")
        codec.sample_rate = self.rate
        codec.layout = "mono"
        codec.format = "s16p"
        codec.options = {"block_size": str(self.block_bytes)}
        last_audio = time.monotonic()
        pending = bytearray()
        microphone = self.microphone_in_use
        gain = PC_DUPLEX_GAIN if microphone and microphone.is_set() else 1.0
        while samples is not None:
            now = time.monotonic()
            if self.audible(samples):
                last_audio = now
            elif now - last_audio >= 1:
                break
            target_gain = PC_DUPLEX_GAIN if microphone and microphone.is_set() else 1.0
            if target_gain != gain:
                samples = (samples * np.linspace(gain, target_gain, len(samples))).astype(samples.dtype)
                gain = target_gain
            elif gain != 1.0:
                samples = (samples * gain).astype(samples.dtype)
            frame = av.AudioFrame.from_ndarray(samples.reshape(1, -1), format="s16p", layout="mono")
            frame.sample_rate = self.rate
            for packet in codec.encode(frame):
                pending.extend(bytes(packet))
            # Two blocks use the paced CDC writes shared with MP3 streaming.
            if len(pending) >= 2 * self.block_bytes:
                yield bytes(pending)
                pending.clear()
            samples = self.read(timeout=0.22)
        if pending:
            yield bytes(pending)
