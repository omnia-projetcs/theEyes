"""Optional, local wake phrase. Keep recognition off the USB read loop."""

from collections import deque
from concurrent.futures import ThreadPoolExecutor
import re
import time
import unicodedata

import numpy as np
from faster_whisper import WhisperModel


def is_wake_phrase(text, language="en"):
    words = unicodedata.normalize("NFKD", text.lower()).encode("ascii", "ignore").decode()
    words = re.sub("[^a-z0-9]+", " ", words).strip()
    # Whisper Base also writes French “Hé” as “Aïe” or “8” in isolation.
    return bool(re.fullmatch(r"(?:hey|hei|eh|he|hi) bob", words)
                or (language == "fr" and words in ("aie bob", "8 bob", "et bob", "aide bob")))


class WakeWord:
    def __init__(self, directory, language="en"):
        self.path = directory / "models" / "whisper-base"
        self.language = language
        self.worker = ThreadPoolExecutor(max_workers=1, thread_name_prefix="bob-wake")
        self.recognizer = None
        self.job = None
        self.error = ""
        self.enabled = False
        self.listening = False
        self.session = 0
        self.noise = 18
        self.pre = deque(maxlen=10)
        self.levels = deque(maxlen=25)
        self.reset()

    def reset(self):
        self.pre.clear()
        self.levels.clear()
        self.blocks = []
        self.voiced = self.quiet = 0
        self.peak = 0

    def close(self):
        self.pause()
        self.worker.shutdown(wait=True, cancel_futures=True)

    def pause(self):
        if self.listening:
            self.listening = False
            self.session += 1
            self.noise = 18
            self.reset()

    def poll(self, enabled, idle):
        if not enabled or not idle:
            self.pause()
        if not enabled:
            self.error = ""
            self.enabled = False
        elif not self.enabled and not self.job:
            self.enabled = True
            if self.recognizer is None:
                self.job = self.worker.submit(
                    WhisperModel, str(self.path), device="cpu", compute_type="int8",
                    cpu_threads=2, local_files_only=True,
                )
        if self.job and self.job.done():
            job, self.job = self.job, None
            try:
                result = job.result()
            except (OSError, RuntimeError, ValueError):
                self.error = "Whisper Base indisponible. Vérifie le modèle local."
                self.pause()
                return False
            if isinstance(result, tuple):
                session, detected, started = result
                if detected and self.listening and session == self.session and time.monotonic() - started < 3:
                    self.pause()
                    return True
            else:
                self.recognizer = result
        self.listening = bool(enabled and idle and self.recognizer and not self.error)
        return False

    def feed(self, pcm):
        if not self.listening or self.job:
            return
        # The board emits 20 ms frames. Keep 200 ms of context before speech.
        samples = np.frombuffer(pcm, "<i2").astype(np.float32)
        level = float(samples.std())
        # Room noise can straddle the initial speech threshold. Use both loud
        # and quiet frames, ignoring occasional peaks in this half-second window.
        self.levels.append(level)
        if len(self.levels) == self.levels.maxlen:
            ordered = sorted(self.levels)
            if ordered[22] <= 1.8 * ordered[2] and ordered[12] > self.noise * 1.35:
                self.noise = ordered[12]
                if max(level, self.peak) < self.noise * 2.2:
                    self.reset()
                    return
        active = level > max(28, self.noise * 2.2)
        if not self.blocks:
            if not active:
                self.noise += (level - self.noise) * 0.05
                self.pre.append(pcm)
                return
            self.blocks.extend(self.pre)
        self.blocks.append(pcm)
        self.peak = max(self.peak, level)
        self.voiced += int(active)
        self.quiet = 0 if active else self.quiet + 1
        if self.quiet >= 14 or len(self.blocks) >= 135:
            if 6 <= self.voiced <= 105:
                self.job = self.worker.submit(self.recognize, self.session, b"".join(self.blocks))
            self.reset()

    def recognize(self, session, pcm):
        started = time.monotonic()
        samples = np.frombuffer(pcm, "<i2").astype(np.float32)
        samples -= samples.mean()
        samples /= max(100, np.max(np.abs(samples)))
        segments, _ = self.recognizer.transcribe(
            samples, language=self.language, beam_size=2, condition_on_previous_text=False, max_new_tokens=10,
            hotwords="Bob" if self.language == "fr" else None,
        )
        return session, is_wake_phrase(" ".join(s.text for s in segments), self.language), started
