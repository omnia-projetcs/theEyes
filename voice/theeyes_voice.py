#!/usr/bin/env python3
"""Local French voice service for Bob over USB."""

import argparse
import base64
import binascii
import contextlib
from ctypes import CDLL
from datetime import datetime, timedelta
import io
from itertools import chain
import json
import os
from pathlib import Path
import random
import re
import signal
import socket
import sqlite3
import struct
import subprocess
import time
import unicodedata
from urllib import error, request
import wave
from zoneinfo import ZoneInfo

# Runtime models are loaded only from explicit local paths.
os.environ["HF_HUB_OFFLINE"] = "1"
os.environ["HF_HUB_DISABLE_TELEMETRY"] = "1"

import av
import ctranslate2
import numpy as np
import onnxruntime
import serial
from faster_whisper import WhisperModel
from piper import PiperVoice

from notifications import NotificationError, Notifications, announcement, configure
from pc_speaker import PcSpeaker

onnxruntime.disable_telemetry_events()

ROOT = Path(__file__).resolve().parents[1]
RUNTIME = ROOT / ".runtime" / "voice"
RATE = 16000
PACKET_BYTES = 512
MUSIC_BLOCK_BYTES = 512
USB_AUDIO_BATCH_BYTES = 4096
MAX_RECORDING = 10 * RATE
MAX_PLAYBACK = 22 * RATE
ASSISTANT_NAME = "Bob"
MUSIC_DIR = Path("/home/nico/Musique")
VOICE_MODEL = "fr_FR-tom-medium.onnx"
ASR_MODEL = "whisper-large-v3-turbo"
ASR_HOTWORDS = "À minuit, à midi, un réveil, une alarme"
MISUNDERSTOOD_REPLY = "Je n’ai pas compris ta demande."
PARIS = ZoneInfo("Europe/Paris")
ALARM_MENTION = re.compile(
    r"\b(?:alarmes?|reveils?|sonneries?|reveill(?:e|er|ez) moi|"
    r"(?:me|te|le|la|nous|vous) reveill(?:e|er|era|erai))\b"
)
ASK_ALARM_TIME = "À quelle heure veux-tu régler l’alarme ? Dis par exemple « à sept heures trente »."
ASK_ALARM_COMMAND = "Dis par exemple « Mets une alarme à sept heures trente » ou « Annule l’alarme »."
FRENCH_NUMBERS = {
    name: value for value, name in enumerate(
        "zero un deux trois quatre cinq six sept huit neuf dix onze douze treize quatorze quinze seize".split()
    )
}
FRENCH_NUMBERS["une"] = 1
FRENCH_TENS = {"dix": 10, "vingt": 20, "trente": 30, "quarante": 40, "cinquante": 50}

SYSTEM_PROMPT = (
    f"Tu es {ASSISTANT_NAME}, un petit assistant vocal. Réponds naturellement en français. "
    "Pour une question simple, réponds en une phrase. Limite-toi à deux phrases courtes. "
    "Tes réponses seront lues à voix haute. Utilise du texte brut et évite les listes, "
    "les symboles décoratifs et le Markdown. Si tu ignores une réponse, dis-le. "
    "Tu réponds aux questions de conversation. Toute action sur un appareil est gérée hors de cette conversation. "
    "N’affirme jamais avoir exécuté ou planifié une action. "
    f"Si la demande est incompréhensible ou commande une action inconnue, réponds exactement « {MISUNDERSTOOD_REPLY} »"
)


class LinkError(RuntimeError):
    """The device rejected a command or stopped responding."""


class LinkTimeout(LinkError):
    """The command may be retried if its transport acknowledgement was lost."""


class AudioBufferBusy(LinkError):
    """The speaker has enough audio queued for now."""


class PacketRetry(LinkError):
    """The device rejected a packet before acknowledging it."""


class ListeningAgain(Exception):
    """The user tapped the screen to start another turn."""


class AlarmRinging(Exception):
    """The device interrupted the current turn to ring an alarm."""


class Device:
    def __init__(self, path):
        self.port = serial.Serial(str(path), 115200, timeout=0.08, write_timeout=2, exclusive=True)
        self.music_underruns = 0

    def close(self):
        self.port.close()

    def send(self, command):
        data = (command + "\n").encode("ascii")
        if len(data) < 1024:
            self.port.write(data)
            return
        # Pace a long CDC transfer so the ESP32 drains its 64-byte USB endpoint.
        for offset in range(0, len(data), 64):
            self.port.write(data[offset:offset + 64])
            if offset + 64 < len(data):
                time.sleep(0.001)

    def line(self, timeout=0.4):
        deadline = time.monotonic() + timeout
        line = bytearray()
        while time.monotonic() < deadline:
            chunk = self.port.readline(256)
            if chunk:
                line.extend(chunk)
                if line.endswith(b"\n"):
                    return line.decode("ascii", errors="replace").strip()
                if len(line) > 1024:
                    raise LinkError("Ligne USB trop longue")
        if line:
            raise LinkError("Ligne USB interrompue")
        return ""

    def wait(self, expected, timeout=3):
        deadline = time.monotonic() + timeout
        while (remaining := deadline - time.monotonic()) > 0:
            line = self.line(min(0.4, remaining))
            if line == expected or line.startswith(expected + " "):
                return line
            if expected in ("VOICE playing", "VOICE music-draining") and line == "VOICE done":
                return line
            if line.startswith("VOICE music-stats "):
                self.music_underruns = int(line.rsplit(" ", 1)[-1])
            if line in ("VOICE interrupt", "VOICE recording"):
                raise ListeningAgain
            if line == "ALARM ringing" and expected not in ("ALARM status", "ALARM cancelled"):
                raise AlarmRinging
            if line.startswith("VOICE busy "):
                raise AudioBufferBusy(line)
            if line.startswith("VOICE retry "):
                raise PacketRetry(line)
            if line.startswith("VOICE error "):
                raise LinkError(line)
        raise LinkTimeout(f"Aucune réponse USB pour {expected}")

    def exchange(self, command, expected, *, ack_timeout=0.8):
        failures = 0
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            self.send("\n" + command)
            try:
                return self.wait(expected, timeout=ack_timeout)
            except AudioBufferBusy:
                time.sleep(0.018)
            except (LinkTimeout, PacketRetry):
                failures += 1
                if failures == 4:
                    raise
                time.sleep(0.025 * failures)
        raise LinkTimeout(f"Aucune confirmation USB pour {expected}")

    def activate(self):
        self.port.reset_input_buffer()
        diagnostic = ""
        for _ in range(3):
            self.send("\nvoice on")
            deadline = time.monotonic() + 2.5
            while time.monotonic() < deadline:
                line = self.line()
                if line.startswith("VOICE ready "):
                    _, _, revision, rate = line.split()
                    if int(rate) != RATE:
                        raise LinkError("Fréquence audio du firmware incompatible")
                    self.sync_clock()
                    return revision
                if line.startswith("VOICE error "):
                    raise LinkError(f"{line} {diagnostic}".strip())
                if line.startswith("theEyes:") and not line.startswith("theEyes: use status"):
                    diagnostic = line
        raise LinkError("Le mode vocal ne répond pas sur le port USB")

    def sync_clock(self):
        self.send(f"clock {int(time.time())}")

    def set_alarm(self, when):
        timestamp = int(when.timestamp())
        self.sync_clock()
        self.exchange(f"alarm set {timestamp}", f"ALARM set {timestamp}")
        state = self.exchange("alarm status", "ALARM status")
        if not state.startswith(f"ALARM status {timestamp} "):
            raise LinkError("L’heure relue sur l’ESP32 diffère de l’alarme demandée")

    def cancel_alarm(self):
        state = self.exchange("alarm status", "ALARM status")
        if state == "ALARM status 0 quiet":
            return False
        self.exchange("alarm cancel", "ALARM cancelled")
        return True

    def read_audio(self, samples):
        if not (0 < samples <= MAX_RECORDING):
            raise LinkError("Taille d’enregistrement USB invalide")
        length = samples * 2
        audio = bytearray()
        deadline = time.monotonic() + 8
        while len(audio) < length and time.monotonic() < deadline:
            audio.extend(self.port.read(min(8192, length - len(audio))))
        if len(audio) != length:
            raise LinkError("Enregistrement USB interrompu")
        return bytes(audio)

    def play(self, pcm, *, notification=False):
        if len(pcm) % 2:
            raise ValueError("Échantillon PCM16 incomplet")
        count = len(pcm) // 2
        if not (0 < count <= MAX_PLAYBACK):
            raise ValueError("Taille de la réponse vocale invalide")
        packet_bytes = PACKET_BYTES
        if notification:
            if self.exchange(f"voice notify {count}", "VOICE notify") != "VOICE notify ready":
                return False
        else:
            if self.exchange(f"voice play {count}", "VOICE send") == "VOICE send bulk":
                packet_bytes = USB_AUDIO_BATCH_BYTES
        for start in range(0, len(pcm), packet_bytes):
            self.send_audio_packet(start, pcm[start:start + packet_bytes])
        if self.exchange("voice commit", "VOICE playing") != "VOICE done":
            self.wait("VOICE done", timeout=count / RATE + 3)
        return True

    def send_audio_packet(self, offset, packet, *, realtime=False):
        check = binascii.crc_hqx(packet, 0xFFFF)
        encoded = base64.b64encode(packet).decode("ascii")
        self.exchange(
            f"voice data {offset} {check:04x} {encoded}", f"VOICE ack {offset + len(packet)}",
            ack_timeout=0.18 if realtime else 0.8,
        )

    def play_music(self, packets, *, from_pc=False):
        first = next(packets, None)
        if first is None:
            return False
        self.music_underruns = 0
        command = "voice music pc" if from_pc else "voice music ima"
        self.exchange(command, "VOICE music-ready")
        offset = 0
        for packet in chain((first,), packets):
            self.send_audio_packet(offset, packet, realtime=from_pc)
            offset += len(packet)
        if self.exchange("voice music-end", "VOICE music-draining") != "VOICE done":
            # The device can still have four seconds queued plus its I2S buffers.
            self.wait("VOICE done", timeout=7)
        return True

    def play_track(self, path):
        command = [
            "ffmpeg", "-v", "error", "-nostdin", "-protocol_whitelist", "file,pipe",
            "-f", "mp3", "-i", str(path), "-vn", "-af", "volume=0.7",
            "-ac", "1", "-ar", str(RATE), "-c:a", "adpcm_ima_wav",
            "-block_size", str(MUSIC_BLOCK_BYTES), "-map_metadata", "-1", "-f", "wav", "pipe:1",
        ]
        with subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL) as decoder:
            try:
                return self.play_music(ima_music_packets(decoder.stdout)) and decoder.wait() == 0
            finally:
                if decoder.poll() is None:
                    decoder.terminate()


def ima_music_packets(stream):
    header = stream.read(12)
    if not header:
        return
    if len(header) != 12 or header[:4] != b"RIFF" or header[8:] != b"WAVE":
        raise RuntimeError("Flux WAV de musique invalide")

    format_seen = False
    remaining = 0
    while True:
        chunk = stream.read(8)
        if len(chunk) != 8:
            raise RuntimeError("En-tête de musique incomplet")
        kind, length = struct.unpack("<4sI", chunk)
        if kind == b"data":
            if not format_seen:
                raise RuntimeError("Format de musique absent")
            remaining = None if length == 0xFFFFFFFF else length
            break
        if length > 65536:
            raise RuntimeError("En-tête de musique trop grand")
        contents = stream.read(length + length % 2)
        if len(contents) != length + length % 2:
            raise RuntimeError("Bloc WAV incomplet")
        if kind == b"fmt ":
            if length < 20:
                raise RuntimeError("Format de musique incomplet")
            codec, channels, rate, _, alignment, bits, _, frames = struct.unpack_from("<HHIIHHHH", contents)
            if (codec, channels, rate, alignment, bits, frames) != (
                17, 1, RATE, MUSIC_BLOCK_BYTES, 4, 1 + (MUSIC_BLOCK_BYTES - 4) * 2,
            ):
                raise RuntimeError("Format de musique incompatible avec Bob")
            format_seen = True

    while remaining is None or remaining > 0:
        size = USB_AUDIO_BATCH_BYTES if remaining is None else min(USB_AUDIO_BATCH_BYTES, remaining)
        packet = stream.read(size)
        if not packet and remaining is None:
            return
        if not packet or len(packet) % MUSIC_BLOCK_BYTES:
            raise RuntimeError("Bloc de musique incomplet")
        if remaining is not None:
            remaining -= len(packet)
        yield packet


def normalized_words(text):
    normalized = unicodedata.normalize("NFKD", text.casefold())
    return re.sub(r"[^a-z0-9]+", " ", "".join(c for c in normalized if not unicodedata.combining(c))).strip()


def wants_music(transcription):
    words = normalized_words(transcription)
    if re.fullmatch(r"(?:bob )?(?:(?:(?:de la|la|une) )?musique|mp3|les mp3)(?: s il te plait)?", words):
        return True
    return bool(re.search(
        r"\b(?:mets|met|mettre|lance|lancer|joue|jouer|passe|passer|ecouter)"
        r"(?: (?:moi|nous|un|une|peu|de|la|du|des|les|ma|mes))* (?:musique|mp3|morceau)\b",
        words,
    ))


def alarm_words(text):
    text = re.sub(r"(?<=\d)\s*:\s*(?=\d)", " h ", text)
    words = re.sub(r"(?<=\d)h(?=\d| |$)", " h ", normalized_words(text))
    # Whisper can split or misread the short clock word when it is said on its own.
    words = re.sub(r"\b(?:mi nuit|minui|minivi|minibi)\b", "minuit", words)
    words = re.sub(r"\baminibi\b", "a minuit", words)
    return " ".join(words.split())


def alarm_request(words):
    words = re.sub(
        r"^(?:bob )?(?:oui )?(?:s il te plait )?"
        r"(?:(?:est ce que tu (?:peux|pourrais)|peux tu|tu peux|pourrais tu|tu pourrais|"
        r"(?:je voudrais|j aimerais|je veux|il me faudrait)(?: que tu)?) )?",
        "", words,
    )
    words = re.sub(r" (?:s il te plait|merci)$", "", words)
    if re.fullmatch(
        r"(?:(?:m|me) )?(?:annuler?|supprimer?|enlever?) (?:moi )?(?:(?:toutes?|tous) )?"
        r"(?:(?:l|la|le|les|mon|ma|mes) )?(?:alarmes?|reveils?|sonneries?)",
        words,
    ):
        return "cancel", ""
    command = re.fullmatch(
        r"(?:(?:(?:(?:me|nous) )?(?:mets?|mais|mette[sz]?|mettre|programme[rsz]?|regle[rsz]?|"
        r"cree[rsz]?|ajoute[rsz]?|active[rsz]?|planifie[rsz]?|fais|faire) (?:moi |nous )?)?"
        r"(?:pour )?(?:(?:une|un|l|le|mon|ma) )?(?:(?:nouvelle|nouveau) )?(?:alarme|reveils?|sonnerie)"
        r"|reveill(?:e|er|ez) moi|pour (?:me|nous|le|la) reveill(?:e|er)|fais (?:moi )?sonner)(?: (.*))?",
        words,
    )
    if command:
        return "set", command[1] or ""
    if ALARM_MENTION.search(words):
        return "clarify", ""
    return None, words


def french_number(words):
    if re.fullmatch(r"[0-9]{1,2}", words):
        return int(words)
    if words in FRENCH_NUMBERS:
        return FRENCH_NUMBERS[words]
    tens, _, rest = words.partition(" ")
    if tens in FRENCH_TENS:
        unit = FRENCH_NUMBERS.get(rest.removeprefix("et "), -1) if rest else 0
        if 0 <= unit <= 9:
            return FRENCH_TENS[tens] + unit
    return -1


def alarm_time(words, now):
    day = re.search(
        r"\b(demain|aujourd hui|ce matin|ce soir|cet apres midi|cette nuit)(?: (matin|soir))?\b", words,
    )
    if day:
        words = " ".join((words[:day.start()] + words[day.end():]).split())
    words = re.sub(r"^(?:(?:pour|a|sur) )+", "", words)
    period = re.search(r" (du matin|du soir|de l apres midi)$", words)
    if period:
        words = words[:period.start()]

    hours = re.fullmatch(r"(.+?) (?:h|heures?)(?: (.+))?", words)
    named_hour = re.fullmatch(r"(midi|minuit)(?: (.+))?", words)
    hour_text, minute_text = (hours or named_hour).groups() if hours or named_hour else (words, None)
    hour = {"midi": 12, "minuit": 0}.get(hour_text)
    if hour is None:
        hour = french_number(hour_text)
    minute_text = re.sub(r" minutes?$", "", (minute_text or "").removeprefix("et "))
    minute = {"": 0, "quart": 15, "demi": 30, "demie": 30}.get(minute_text)
    if minute is None:
        minute = french_number(minute_text)
    meridiem = period[1] if period else None
    if not meridiem and day:
        meridiem = day[2] or {"ce matin": "matin", "ce soir": "soir", "cet apres midi": "de l apres midi"}.get(day[1])
    if meridiem and 1 <= hour <= 12:
        hour = hour % 12 + (0 if meridiem in ("matin", "du matin") else 12)
    if not (0 <= hour < 24 and 0 <= minute < 60):
        return None

    if day:
        next_day = day[1] == "demain" or (hour == 0 and day[1] in ("ce soir", "cette nuit"))
        days = (1,) if next_day else (0,)
    else:
        days = (0, 1)
    for offset in days:
        date = now.date() + timedelta(days=offset)
        local = datetime(date.year, date.month, date.day, hour, minute)
        for fold in (0, 1):
            candidate = local.replace(tzinfo=PARIS, fold=fold)
            timestamp = candidate.timestamp()
            # A skipped hour in spring does not round-trip to the requested wall time.
            if timestamp > now.timestamp() and datetime.fromtimestamp(timestamp, PARIS).replace(tzinfo=None) == local:
                return candidate
    return None


def confirm_alarm(device, models, when, now):
    try:
        device.set_alarm(when)
    except LinkError:
        listen_again(device, models, "Je n’ai pas pu programmer l’alarme. Tu peux réessayer.")
        return
    print("Alarme programmée et relue sur l’ESP32.", flush=True)
    minutes = f" {when.minute}" if when.minute else ""
    if when.hour == 0:
        reply = f"Alarme réglée pour cette nuit à minuit{minutes}."
    else:
        day = "aujourd’hui" if when.date() == now.date() else "demain"
        hours = "heure" if when.hour == 1 else "heures"
        reply = f"Alarme réglée pour {day} à {when.hour} {hours}{minutes}."
    device.play(models.synthesize(reply))


def music_files(root):
    root = root.resolve()
    return [p for p in root.rglob("*") if p.suffix.lower() == ".mp3" and p.is_file()
            and p.resolve().is_relative_to(root)]


def listen_again(device, models, message=None):
    if message:
        device.play(models.synthesize(message))
    device.send("\nvoice listen")


def play_shuffled_music(device, models):
    last_track = None
    while True:
        tracks = music_files(MUSIC_DIR)
        if not tracks:
            listen_again(device, models, "Je n’ai trouvé aucun MP3 dans ton dossier Musique.")
            return
        random.shuffle(tracks)
        if len(tracks) > 1 and tracks[0] == last_track:
            tracks.append(tracks.pop(0))
        playable = False
        for track in tracks:
            if device.play_track(track):
                playable = True
                last_track = track
                print(f"MP3 terminé : {track.name} (coupures USB : {device.music_underruns}).", flush=True)
        if not playable:
            listen_again(device, models, "Je n’ai pas réussi à lire les MP3 du dossier Musique.")
            return


class LocalModels:
    def __init__(self, directory):
        self.directory = directory.resolve()
        self.history = []
        self.server = None
        self.server_log = None
        self.http = request.build_opener(request.ProxyHandler({}))
        self.piper = PiperVoice.load(str(self.directory / "models" / "piper" / VOICE_MODEL))
        self.whisper_device = "cpu"
        try:
            if ctranslate2.get_cuda_device_count():
                CDLL("libcublas.so.12")
                CDLL("libcudnn_ops.so.9")
                self.whisper = self.load_whisper("cuda")
                self.whisper_device = "cuda"
        except (OSError, RuntimeError) as exc:
            print(f"Whisper reprend sur le processeur : {exc}", flush=True)
        if self.whisper_device == "cpu":
            self.whisper = self.load_whisper("cpu")
        print(f"Whisper prêt sur {self.whisper_device.upper()}.", flush=True)

    def load_whisper(self, device):
        return WhisperModel(
            str(self.directory / "models" / ASR_MODEL),
            device=device,
            compute_type="float16" if device == "cuda" else "int8",
            cpu_threads=min(os.cpu_count() or 4, 8),
            local_files_only=True,
        )

    def start_chat(self):
        vulkan_server = self.directory / "llama-vulkan" / "llama-server"
        if vulkan_server.is_file():
            try:
                devices = subprocess.run(
                    [str(vulkan_server), "--list-devices"], stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT, text=True, timeout=8, check=True,
                )
                nvidia = re.search(r"^\s*(Vulkan\d+): NVIDIA\b", devices.stdout, re.MULTILINE)
                if nvidia:
                    self.start_chat_server(vulkan_server, device=nvidia[1])
                    print("Qwen prêt avec Vulkan sur NVIDIA.", flush=True)
                    return
            except (OSError, RuntimeError, subprocess.SubprocessError):
                self.close()
                print("Qwen reprend sur le processeur après un échec Vulkan.", flush=True)
        self.start_chat_server(self.directory / "llama" / "llama-server")

    def start_chat_server(self, executable, device=None):
        with socket.socket() as reserve:
            reserve.bind(("127.0.0.1", 0))
            port = reserve.getsockname()[1]
        self.endpoint = f"http://127.0.0.1:{port}"
        self.server_log = (self.directory / "llama.log").open("w", encoding="utf-8")
        self.server = subprocess.Popen(
            [
                str(executable),
                "--model", str(self.directory / "models" / "qwen3-4b-instruct-q4_k_m.gguf"),
                "--host", "127.0.0.1",
                "--port", str(port),
                "--ctx-size", "2048",
                "--parallel", "1",
                "--threads", str(min(os.cpu_count() or 4, 12)),
                "--n-gpu-layers", "99" if device else "0",
                *(["--device", device] if device else []),
            ],
            stdout=self.server_log,
            stderr=subprocess.STDOUT,
        )
        deadline = time.monotonic() + 65
        while time.monotonic() < deadline and self.server.poll() is None:
            try:
                with self.http.open(self.endpoint + "/health", timeout=1) as response:
                    if response.status == 200:
                        return
            except (error.URLError, TimeoutError):
                time.sleep(0.25)
        raise RuntimeError(f"llama.cpp n’a pas démarré. Voir {self.directory / 'llama.log'}")

    def close(self):
        if self.server and self.server.poll() is None:
            self.server.terminate()
            try:
                self.server.wait(timeout=4)
            except subprocess.TimeoutExpired:
                self.server.kill()
                self.server.wait()
        if self.server_log:
            self.server_log.close()

    def transcribe(self, pcm):
        samples = np.frombuffer(pcm, dtype="<i2").astype(np.float32)
        if len(samples) < RATE // 5:
            return ""
        # Remove low-frequency rumble and normalize against speech, not a single tap.
        padded = np.pad(samples, (80, 80), mode="edge")
        samples -= np.convolve(padded, np.full(161, 1 / 161, dtype=np.float32), mode="valid")
        level = np.percentile(np.abs(samples), 99)
        if level < 14:
            return ""
        frame_size = RATE // 50
        frames = samples[:len(samples) // frame_size * frame_size].reshape(-1, frame_size)
        frame_levels = np.sqrt(np.mean(frames * frames, axis=1))
        room_level = np.percentile(frame_levels, 20)
        # Require a speech-length change in level before boosting a quiet recording.
        if np.count_nonzero(frame_levels > max(10.0, room_level * 1.6)) < 4:
            return ""
        samples *= min(32.0, 13_000 / level) / 32_768
        np.clip(samples, -1.0, 1.0, out=samples)
        try:
            return self.decode_speech(samples)
        except RuntimeError as exc:
            if self.whisper_device != "cuda":
                raise
            print(f"Whisper reprend sur le processeur : {exc}", flush=True)
            self.whisper = self.load_whisper("cpu")
            self.whisper_device = "cpu"
            return self.decode_speech(samples)

    def decode_speech(self, samples):
        segments, _ = self.whisper.transcribe(
            samples, language="fr", beam_size=5, vad_filter=True, condition_on_previous_text=False,
            hotwords=ASR_HOTWORDS,
            vad_parameters={"threshold": 0.32, "min_speech_duration_ms": 80,
                            "min_silence_duration_ms": 350, "speech_pad_ms": 300},
        )
        return " ".join(segment.text.strip() for segment in segments if segment.text.strip())

    def answer(self, text):
        user = {"role": "user", "content": text[:1000]}
        messages = [{"role": "system", "content": SYSTEM_PROMPT}, *self.history, user]
        body = json.dumps({
            "messages": messages,
            "max_tokens": 64,
            "temperature": 0.33,
            "stream": False,
        }).encode("utf-8")
        query = request.Request(
            self.endpoint + "/v1/chat/completions",
            data=body,
            headers={"Content-Type": "application/json"},
        )
        with self.http.open(query, timeout=55) as response:
            result = json.load(response)["choices"][0]["message"]["content"]
        reply = " ".join((result or "").replace("*", "").replace("#", "").split())
        if not reply:
            return "Je n’ai pas de réponse pour l’instant."
        self.history = [*self.history, user, {"role": "assistant", "content": reply}][-6:]
        return reply

    def synthesize(self, text):
        stream = io.BytesIO()
        with wave.open(stream, "wb") as wav:
            self.piper.synthesize_wav(text, wav)
        stream.seek(0)
        with wave.open(stream, "rb") as wav:
            if wav.getnchannels() != 1 or wav.getsampwidth() != 2:
                raise RuntimeError("Format audio Piper inattendu")
            rate = wav.getframerate()
            samples = np.frombuffer(wav.readframes(wav.getnframes()), dtype="<i2")
        if len(samples) == 0:
            raise RuntimeError("Piper a produit une réponse vide")
        count = min(int(len(samples) * RATE / rate), MAX_PLAYBACK)
        positions = np.arange(count) * (rate / RATE)
        resampled = np.interp(positions, np.arange(len(samples)), samples) * 0.80
        if count == MAX_PLAYBACK:
            resampled[-RATE // 20:] *= np.linspace(1, 0, RATE // 20)
        return resampled.astype("<i2").tobytes()


def conversation(device, models, notifications, pc_speaker):
    revision = device.activate()
    pc_speaker.discard()
    print(f"{ASSISTANT_NAME} prêt pour la voix locale, carte {revision.upper()}.", flush=True)
    next_ping = time.monotonic() + 4
    next_clock_sync = time.monotonic() + 3600
    awaiting_alarm_time = False
    recording = False
    alarm_ringing = False
    notification_animation = False
    pc_speaker_supported = False
    reported_missing_animation = False
    next_notification = 0
    announced = None
    while True:
        try:
            line = device.line()
            if line.startswith("VOICE record "):
                recording = False
                audio = device.read_audio(int(line.split()[-1]))
                started = time.monotonic()
                heard = models.transcribe(audio)
                recognition_seconds = time.monotonic() - started
                words = alarm_words(heard)
                action, alarm_text = alarm_request(words)
                now = datetime.now(PARIS)
                when = None
                explicit_time = re.search(r"\b(?:h|heures?|midi|minuit)\b", alarm_text)
                if action == "set" or (action is None and (awaiting_alarm_time or explicit_time)):
                    when = alarm_time(alarm_text, now)
                was_awaiting_alarm_time = awaiting_alarm_time
                awaiting_alarm_time = False
                if action == "cancel":
                    reply = "Alarme annulée." if device.cancel_alarm() else "Aucune alarme n’est programmée."
                    device.play(models.synthesize(reply))
                elif when:
                    confirm_alarm(device, models, when, now)
                elif action == "set" or (was_awaiting_alarm_time and not heard):
                    awaiting_alarm_time = True
                    listen_again(device, models, ASK_ALARM_TIME)
                elif action == "clarify":
                    listen_again(device, models, ASK_ALARM_COMMAND)
                elif wants_music(heard):
                    print("Commande de musique locale reconnue.", flush=True)
                    play_shuffled_music(device, models)
                elif not heard:
                    listen_again(device, models, "Je n’ai pas bien entendu. Tu peux répéter ?")
                else:
                    generation_started = time.monotonic()
                    reply = models.answer(heard)
                    generation_seconds = time.monotonic() - generation_started
                    if ALARM_MENTION.search(normalized_words(reply)):
                        listen_again(device, models, ASK_ALARM_COMMAND)
                    elif normalized_words(reply) == normalized_words(MISUNDERSTOOD_REPLY):
                        listen_again(device, models, reply)
                    else:
                        device.play(models.synthesize(reply))
                    total = time.monotonic() - started
                    print(
                        f"Réponse vocale terminée en {total:.1f} s "
                        f"(transcription {recognition_seconds:.2f} s, génération {generation_seconds:.2f} s).",
                        flush=True,
                    )
                pc_speaker.discard()
                next_ping = time.monotonic() + 4
            elif line in ("VOICE recording", "VOICE interrupt"):
                recording = True
            elif line == "VOICE cancelled":
                recording = False
                pc_speaker.discard()
            elif line == "VOICE features notifications":
                notification_animation = True
            elif line == "VOICE features pc-speaker":
                pc_speaker_supported = True
            elif line == "ALARM ringing":
                recording = False
                alarm_ringing = True
                print("Alarme déclenchée sur Bob.", flush=True)
            elif line == "ALARM stopped":
                alarm_ringing = False
                pc_speaker.discard()
            elif line.startswith("VOICE error "):
                print(line, flush=True)
                listen_again(device, models)
            elif time.monotonic() >= next_ping:
                device.send("voice ping")
                next_ping = time.monotonic() + 4
                if time.monotonic() >= next_clock_sync:
                    device.sync_clock()
                    next_clock_sync = time.monotonic() + 3600
            elif (pc_speaker_supported and not line and not recording and not alarm_ringing
                  and (samples := pc_speaker.take_audible()) is not None):
                try:
                    device.play_music(pc_speaker.packets(samples), from_pc=True)
                    if device.music_underruns:
                        print(f"Coupures du flux PC détectées par Bob : {device.music_underruns}.", flush=True)
                except (LinkError, av.FFmpegError) as exc:
                    print(f"Lecture audio du PC interrompue ({exc}).", flush=True)
                    device.send("\nvoice ready")
                    pc_speaker.discard()
                next_ping = time.monotonic() + 4
            elif (notifications and not line and not recording and not alarm_ringing
                  and time.monotonic() >= next_notification):
                next_notification = time.monotonic() + 2
                try:
                    if announced is None:
                        pending = notifications.pending()
                        if pending and notification_animation:
                            pcm = models.synthesize(announcement(pending))
                            if device.play(pcm, notification=True):
                                announced = pending
                                pc_speaker.discard()
                                next_ping = time.monotonic() + 4
                        elif pending and not reported_missing_animation:
                            print("Notifications en attente. Mets à jour le firmware de Bob pour les afficher.", flush=True)
                            reported_missing_animation = True
                    if announced is not None:
                        notifications.acknowledge(announced)
                        announced = None
                except serial.SerialException:
                    raise
                except (RuntimeError, OSError, sqlite3.Error) as exc:
                    print(f"Annonce mise en attente : {exc}", flush=True)
                    next_notification = time.monotonic() + 12
        except ListeningAgain:
            recording = True
            print("Lecture interrompue, écoute vocale ouverte.", flush=True)
            next_ping = time.monotonic() + 4
        except AlarmRinging:
            recording = False
            alarm_ringing = True
            print("Alarme déclenchée sur Bob.", flush=True)
            next_ping = time.monotonic() + 4
        except serial.SerialException:
            raise
        except (RuntimeError, error.URLError, TimeoutError, FileNotFoundError) as exc:
            print(f"Tour de parole interrompu : {exc}", flush=True)
            listen_again(device, models)


def find_port(explicit):
    if explicit:
        return explicit
    found = sorted(Path("/dev/serial/by-id").glob("usb-Espressif_USB_JTAG_serial_debug_unit*"))
    if len(found) > 1:
        raise RuntimeError(f"Plusieurs cartes ESP32 détectées. Indique le port de {ASSISTANT_NAME} avec --port.")
    return found[0] if found else None


def serve(port, models, notifications=None):
    last_error = None
    # Keep the PipeWire sink (and its app links) alive across USB reconnects.
    with contextlib.closing(PcSpeaker(RATE, MUSIC_BLOCK_BYTES)) as pc_speaker:
        while True:
            try:
                path = find_port(port)
                if not path:
                    raise serial.SerialException("Carte USB absente")
                with contextlib.closing(Device(path)) as device:
                    try:
                        conversation(device, models, notifications, pc_speaker)
                    finally:
                        with contextlib.suppress(serial.SerialException):
                            device.send("voice off")
            except (serial.SerialException, LinkError) as exc:
                message = str(exc)
                if message != last_error:
                    print(f"En attente de {ASSISTANT_NAME} : {message}", flush=True)
                    last_error = message
                time.sleep(2)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=Path)
    parser.add_argument("--runtime", type=Path, default=RUNTIME)
    tests = parser.add_mutually_exclusive_group()
    tests.add_argument("--self-test", action="store_true", help="Test des trois modèles avec une phrase synthétique")
    tests.add_argument("--speaker-test", action="store_true", help="Lecture d’une phrase de test sur la carte")
    tests.add_argument("--check-notifications", action="store_true", help="Teste les connexions IMAP et Discord sans la carte")
    args = parser.parse_args()
    notifications = None
    if not (args.speaker_test or args.self_test):
        try:
            sources, interval, problems = configure(ROOT / ".env")
        except (NotificationError, OSError) as exc:
            sources, interval, problems = [], 60, [str(exc)]
        for problem in problems:
            print(f"Notifications : {problem}", flush=True)
        if args.check_notifications:
            failed = bool(problems)
            for source in sources:
                try:
                    source.poll(None)
                except NotificationError as exc:
                    print(f"Notifications {source.name} : {exc}", flush=True)
                    failed = True
                else:
                    print(f"Notifications {source.name} : connexion réussie.", flush=True)
            if not sources and not problems:
                print("Aucune source configurée dans .env.", flush=True)
            return int(failed)
        if sources:
            try:
                notifications = Notifications(sources, interval, args.runtime / "notifications.sqlite3")
            except sqlite3.Error as exc:
                print(f"Notifications : état local indisponible ({exc}).", flush=True)

    models = LocalModels(args.runtime)
    with contextlib.ExitStack() as cleanup:
        cleanup.callback(models.close)
        if not args.speaker_test:
            models.start_chat()
        if args.self_test:
            phrase = "Quelle est la capitale du Portugal ?"
            transcription = models.transcribe(models.synthesize(phrase))
            reply = models.answer(transcription)
            output = models.synthesize(reply)
            print(f"{transcription}\n{reply}\nAudio français : {len(output) / (RATE * 2):.2f} s")
            if "portugal" not in transcription.lower() or "lisbonne" not in reply.lower() or not output:
                raise RuntimeError("Le test vocal local n'a pas reproduit la réponse attendue")
            return

        if args.speaker_test:
            path = find_port(args.port)
            if not path:
                raise RuntimeError("Branche la carte ou indique son port avec --port.")
            with contextlib.closing(Device(path)) as device:
                print(f"Carte détectée : {device.activate().upper()}", flush=True)
                try:
                    device.play(models.synthesize(f"Bonjour, je suis {ASSISTANT_NAME}. Tu peux me parler en français."))
                    print(f"Lecture terminée sur {ASSISTANT_NAME}.", flush=True)
                finally:
                    with contextlib.suppress(serial.SerialException):
                        device.send("voice off")
        else:
            if notifications:
                notifications.start()
                cleanup.callback(notifications.stop.set)
            serve(args.port, models, notifications)


def terminate(_signal, _frame):
    raise KeyboardInterrupt


if __name__ == "__main__":
    signal.signal(signal.SIGTERM, terminate)
    try:
        raise SystemExit(main())
    except KeyboardInterrupt:
        pass
    except (OSError, RuntimeError) as exc:
        raise SystemExit(str(exc))
