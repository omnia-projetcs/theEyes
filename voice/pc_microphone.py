"""Expose Bob's microphone as a PipeWire audio source."""

from array import array
from contextlib import suppress
import fcntl
from fractions import Fraction
import shutil
import socket
import subprocess
from termios import FIONREAD
from threading import Event, Lock, Thread
import time

import av


class PcMicrophone:
    def __init__(self, rate):
        self.rate = rate
        self.block_bytes = rate * 2 // 50
        self.pw_cat = shutil.which("pw-cat")
        self.stdbuf = shutil.which("stdbuf")
        self.stopping = Event()
        self.in_use = Event()
        self.thread = None
        self.lock = Lock()
        self.pcm = bytearray()
        self.call_filter = None
        self.call_filter_failed = False
        self.profile = "globe"
        self.peak = 0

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
            self.call_filter = None
            self.peak = 0

    def push(self, pcm):
        with self.lock:
            if not self.in_use.is_set():
                return
            self.peak = max(abs(value) for value in memoryview(pcm).cast("h"))
            if not self.call_filter_failed:
                pcm = self.filter_for_call(pcm)
            self.pcm.extend(pcm)
            # Limit latency when USB delivers several blocks at once.
            overflow = len(self.pcm) - 6 * self.block_bytes
            if overflow > 0:
                del self.pcm[:overflow]

    def filter_for_call(self, pcm):
        try:
            if self.call_filter is None:
                self.call_filter = self.create_call_filter()
            frame = av.AudioFrame(format="s16", layout="mono", samples=len(pcm) // 2)
            frame.sample_rate = self.rate
            frame.planes[0].update(pcm)
            self.call_filter.push(frame)
            output = self.call_filter.pull()
        except av.error.BlockingIOError:
            # The filters buffer a short window before returning the first block.
            return b""
        except (av.error.FFmpegError, ValueError) as exc:
            self.call_filter = None
            self.call_filter_failed = True
            print(f"Filtre du micro de Bob indisponible ({exc}). Le micro utilise le signal brut.", flush=True)
            return pcm
        return bytes(output.planes[0])[:output.samples * 2]

    def create_call_filter(self):
        graph = av.filter.Graph()
        if hasattr(graph, "threads"):
            graph.threads = 1
        nodes = (
            graph.add_abuffer(
                sample_rate=self.rate, format="s16", layout="mono", time_base=Fraction(1, self.rate),
            ),
            graph.add("highpass", "f=70"),
            graph.add("afftdn", "nr=4:nf=-59:gs=8"),
            # A narrow cut targets the room tone measured near 315 Hz.
            graph.add("equalizer", "f=315:t=q:w=7:g=-4"),
            graph.add("equalizer", "f=420:t=q:w=0.9:g=-2.5"),
            graph.add("equalizer", "f=2450:t=q:w=0.85:g=6.5"),
            graph.add("volume", "8dB"),
            graph.add("acompressor", "threshold=0.15:ratio=1.7:attack=12:release=95:knee=2:makeup=1"),
            # Balance the strong low mids measured with Bob inside the printed globe.
            *((graph.add("equalizer", "f=525:t=q:w=1.15:g=-4.5"),
               graph.add("equalizer", "f=1350:t=q:w=0.9:g=4.5")) if self.profile == "globe" else ()),
            # Lift quiet speech while using unity gain at the noise floor.
            graph.add(
                "compand",
                "attacks=0.006:decays=0.05:points=-90/-90|-50/-50|-45/-45|-39/-31|-31/-22|-22/-17|-12/-11|0/0:"
                "soft-knee=3:volume=-65",
            ),
            graph.add("alimiter", "limit=0.5:level=0:latency=1"),
            graph.add("aformat", "sample_fmts=s16"),
            graph.add("asetnsamples", f"n={self.block_bytes // 2}:p=0"),
            graph.add("abuffersink"),
        )
        for source, target in zip(nodes, nodes[1:]):
            source.link_to(target)
        graph.configure()
        return graph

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

    def publish(self):
        command = [self.pw_cat] if not self.stdbuf else [self.stdbuf, "-i0", self.pw_cat]
        # Only run the graph while a client is connected, including on an idle desktop.
        properties = ('{media.class=Audio/Source node.want-driver=false node.name=theeyes-microphone '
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
                    self.feed_source(reader, writer, source)
                finally:
                    # EOF also releases pw-cat if it is waiting for a full audio buffer.
                    writer.shutdown(socket.SHUT_WR)
                    try:
                        source.wait(timeout=1)
                    except subprocess.TimeoutExpired:
                        source.kill()

    def feed_source(self, reader, writer, source):
        buffered_bytes = array("i", [0])
        last_buffered = 0
        last_read = 0.0
        silence = bytes(self.block_bytes)
        buffer_limit = 3 * self.block_bytes
        while source.poll() is None and not self.stopping.wait(0.005 if self.in_use.is_set() else 0.02):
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
