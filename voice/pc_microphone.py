"""Expose Bob's microphone as a PipeWire audio source."""

from array import array
from contextlib import ExitStack, suppress
import fcntl
from pathlib import Path
import shutil
import socket
import subprocess
from termios import FIONREAD
from threading import Event, Lock, Thread
import time


class PcMicrophone:
    def __init__(self, rate):
        self.rate = rate
        self.block_bytes = rate * 2 // 50
        self.pw_cat = shutil.which("pw-cat")
        self.pipewire = shutil.which("pipewire")
        self.stdbuf = shutil.which("stdbuf")
        self.stopping = Event()
        self.in_use = Event()
        self.thread = None
        self.lock = Lock()
        self.pcm = bytearray()

    def start(self):
        if self.pw_cat and self.thread is None:
            self.thread = Thread(target=self.run, name="bob-microphone", daemon=True)
            self.thread.start()

    def close(self):
        self.stopping.set()
        if self.thread is not None:
            self.thread.join()

    def discard(self):
        with self.lock:
            self.pcm.clear()

    def push(self, pcm):
        with self.lock:
            if self.in_use.is_set():
                self.pcm.extend(pcm)
                # Limit latency when USB delivers several blocks at once.
                overflow = len(self.pcm) - 6 * self.block_bytes
                if overflow > 0:
                    del self.pcm[:overflow]

    def run(self):
        while not self.stopping.is_set():
            try:
                self.publish()
            except OSError as exc:
                print(f"Micro de Bob indisponible ({exc}).", flush=True)
            finally:
                self.in_use.clear()
                self.discard()
            self.stopping.wait(10)

    def start_echo_filter(self, cleanup):
        config = Path(__file__).resolve().with_name("pc_echo_cancel.conf")
        if self.pipewire:
            try:
                process = subprocess.Popen([self.pipewire, "-c", str(config)], stdin=subprocess.DEVNULL)
            except OSError as exc:
                print(f"Filtre audio de Bob indisponible ({exc}).", flush=True)
                return None
            cleanup.callback(self.stop_echo_filter, process)
            if not self.stopping.wait(0.25) and process.poll() is None:
                return process
        if not self.stopping.is_set():
            print("Filtre audio de Bob indisponible. Le micro utilise le signal brut.", flush=True)
        return None

    @staticmethod
    def stop_echo_filter(process):
        with suppress(ProcessLookupError):
            process.terminate()
        try:
            process.wait(timeout=1)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()

    def publish(self):
        with ExitStack() as cleanup:
            echo_filter = self.start_echo_filter(cleanup)
            if not self.stopping.is_set():
                self.publish_source(echo_filter)

    def publish_source(self, echo_filter):
        command = [self.pw_cat] if not self.stdbuf else [self.stdbuf, "-i0", self.pw_cat]
        if echo_filter is not None:
            properties = ('{media.class=Audio/Source node.name=theeyes-microphone-raw '
                          'node.description="Bob (USB, brut)" priority.session=0}')
        else:
            properties = ('{media.class=Audio/Source node.name=theeyes-microphone '
                          'node.description="Bob (USB)" priority.session=1}')
        reader, writer = socket.socketpair()
        with reader, writer:
            writer.setblocking(False)
            with subprocess.Popen([
                *command, "--playback", "--raw", "--target", "0", "--media-category", "Capture",
                "--rate", str(self.rate), "--channels", "1", "--channel-map", "MONO",
                "--format", "s16", "--latency", "30ms", "--properties", properties, "-",
            ], stdin=reader) as source:
                try:
                    self.feed_source(reader, writer, source, echo_filter)
                finally:
                    # EOF also releases pw-cat if it is waiting for a full audio buffer.
                    writer.shutdown(socket.SHUT_WR)
                    try:
                        source.wait(timeout=1)
                    except subprocess.TimeoutExpired:
                        source.kill()

    def feed_source(self, reader, writer, source, echo_filter):
        buffered_bytes = array("i", [0])
        last_buffered = 0
        last_read = 0.0
        silence = bytes(self.block_bytes)
        buffer_limit = 3 * self.block_bytes
        while source.poll() is None and not self.stopping.wait(0.005 if self.in_use.is_set() else 0.02):
            if echo_filter is not None and echo_filter.poll() is not None:
                return
            fcntl.ioctl(reader, FIONREAD, buffered_bytes)
            buffered = buffered_bytes[0]
            now = time.monotonic()
            # PipeWire pulls from stdin only while the graph is using this source.
            if buffered < last_buffered:
                last_read = now
                self.in_use.set()
            elif self.in_use.is_set() and now - last_read >= 0.25:
                self.in_use.clear()
                self.discard()
                with suppress(BlockingIOError):
                    reader.recv(buffer_limit, socket.MSG_DONTWAIT)
                buffered = 0

            last_buffered = buffered
            room = (buffer_limit - buffered) // 2 * 2
            if room <= 0:
                continue
            with self.lock:
                if self.pcm:
                    sent = writer.send(self.pcm[:room])
                    del self.pcm[:sent]
                elif buffered < self.block_bytes:
                    sent = writer.send(silence[:room])
                else:
                    sent = 0
            last_buffered += sent
