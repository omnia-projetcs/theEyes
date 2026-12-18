"""Local settings, desktop events and explicit preferences for Bob."""

from dataclasses import asdict, dataclass, replace
from datetime import datetime
import json
import os
from pathlib import Path
import re
import subprocess
from tempfile import NamedTemporaryFile
from threading import Event, Lock, Thread
import time


COLORS = {"mint": "000000", "sky": "99DFFF", "lilac": "D3BDFF", "peach": "FFD1AD"}
FACES = ("work", "think", "success", "worried", "hot", "curious", "yawn")
ARCADE = ("duel", "flight", "tower", "stop")
# The order is part of the USB protocol. See IdleAnimations.h.
ANIMATIONS = (
    ("space", "Espace"), ("maze", "Labyrinthe"), ("snake", "Serpent"), ("duel", "Duel"),
    ("flight", "Escadrille"), ("tower", "Tour des fûts"), ("summit", "Îles célestes"),
    ("snow", "Neige"), ("rain", "Pluie"), ("sun", "Soleil"), ("leaves", "Feuilles"),
    ("santa", "Père Noël"), ("elf", "Lutin"), ("swallows", "Hirondelles"),
    ("squirrel", "Écureuil"), ("reaper", "Faucheuse"), ("cat", "Petit chat"),
    ("flappy", "Flappy Plume"), ("quest", "Les Trois Astres"), ("astres", "Les Trois Astres 3D"),
    ("fractal", "Fractales"),
)
CAT_BIT = 1 << 16
FLAPPY_BIT = 1 << 17
QUEST_BIT = 1 << 18
ASTRES_BIT = 1 << 19
FRACTAL_BIT = 1 << 20
ORIGINAL_GAMES = (1 << 7) - 1
RECOGNIZERS = ("whisper-large-v3-turbo", "whisper-base")


@dataclass(frozen=True)
class Options:
    meeting: bool = True
    alerts: bool = True
    reactions: bool = False
    personality: bool = False
    night: bool = False
    brightness: int = 0
    eyes: str = "mint"
    volume: int = 100
    wake_word: bool = False
    follow_up: bool = False
    memory: bool = False
    fast: bool = False
    voice: str = "default"
    recognition: str = RECOGNIZERS[0]
    microphone: str = "globe"
    idle_mask: int = (1 << len(ANIMATIONS)) - 1
    idle_delay: int = 300
    idle_pause: int = 240
    season_interval: int = 180
    visitor_interval: int = 30
    cat_interval: int = 60

    def update(self, changes, voices):
        current = asdict(self)
        if not isinstance(changes, dict) or any(
            key not in current or type(val) is not type(current[key]) for key, val in changes.items()
        ):
            raise ValueError("Réglage inconnu ou type incorrect.")
        opts = replace(self, **changes)
        if (opts.eyes not in COLORS or not 0 <= opts.brightness <= 100 or not 1 <= opts.volume <= 100
                or opts.voice not in voices or opts.recognition not in RECOGNIZERS
                or opts.microphone not in ("globe", "compact")
                or not 0 <= opts.idle_mask < 1 << len(ANIMATIONS)
                or not 10 <= opts.idle_delay <= 3600 or not 0 <= opts.idle_pause <= 3600
                or not 10 <= opts.season_interval <= 3600 or not 5 <= opts.visitor_interval <= 3600
                or not 30 <= opts.cat_interval <= 3600):
            raise ValueError("Valeur de réglage incorrecte.")
        return opts

    def display(self):
        return f"companion settings {self.brightness} {COLORS[self.eyes]} {int(self.night)} {int(self.personality)}"

    def idle_settings(self, clock_cat=False, flappy=False, quest=False, astres=False, fractal=False):
        mask = self.idle_mask
        if not clock_cat:
            mask &= ~CAT_BIT
        if not flappy:
            mask &= ~FLAPPY_BIT
        if not quest:
            mask &= ~QUEST_BIT
        if not astres:
            mask &= ~ASTRES_BIT
        if not fractal:
            mask &= ~FRACTAL_BIT
        profile = f"{mask} {self.idle_delay} {self.idle_pause} {self.season_interval} {self.visitor_interval}"
        return f"{profile} {self.cat_interval}" if clock_cat else profile


def save_json(path, data):
    # The temporary file and its replacement are private to the desktop account.
    with NamedTemporaryFile(mode="w", encoding="utf-8", dir=path.parent, delete=False) as out:
        temp = Path(out.name)
        try:
            json.dump(data, out, ensure_ascii=False)
            out.flush()
            os.replace(temp, path)
        finally:
            temp.unlink(missing_ok=True)


def read_json(path, default):
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except FileNotFoundError:
        return default


def gpu_load():
    try:
        out = subprocess.check_output(
            ["nvidia-smi", "--query-gpu=utilization.gpu,temperature.gpu", "--format=csv,noheader,nounits"],
            text=True, timeout=2, stderr=subprocess.DEVNULL,
        )
        return tuple(map(int, out.splitlines()[0].split(",")))
    except (OSError, ValueError, IndexError, subprocess.SubprocessError):
        return None, None


def ram_percent():
    with open("/proc/meminfo", encoding="ascii") as file:
        mem = {key: int(rest.split()[0]) for key, rest in (line.split(":", 1) for line in file)}
    return round(100 * (1 - mem["MemAvailable"] / mem["MemTotal"]))


class Companion:
    def __init__(self, directory, language):
        from wake import WakeWord

        self.directory = directory
        self.language = language
        self.voices = {"default": language.model}
        for path in sorted((directory / "models/piper").glob(f"{language.code}_*.onnx")):
            if path.name != language.model and path.with_suffix(".onnx.json").is_file():
                self.voices[path.stem] = path.name
        self.settings_path = directory / "companion.json"
        self.memory_path = directory / "preferences.json"
        self.options = Options()
        self.status = {"online": False, "microphone": False, "speaker": False, "error": ""}
        self.lock = Lock()
        self.memory_revision = 0
        self.wake = WakeWord(directory, language.code)
        self.stop = Event()
        self.thread = None
        self.face = None
        self.arcade_request = None
        self.alarm_request = None
        self.last_job = None
        self.last_load_face = 0
        self.quiet_until = 0
        self.previous_display = None
        self.idle_sent = None
        self.idle_retry = 0
        try:
            values = read_json(self.settings_path, {})
            # Add new games once, without restarting a disabled arcade rotation.
            if isinstance(values, dict) and type(values.get("idle_mask")) is int:
                if "cat_interval" not in values:
                    values["idle_mask"] |= CAT_BIT
                bits = values.pop("idle_mask_bits", None)
                if bits is None and values["idle_mask"] & ORIGINAL_GAMES:
                    values["idle_mask"] |= FLAPPY_BIT
                if bits in (None, 18) and values["idle_mask"] & (ORIGINAL_GAMES | FLAPPY_BIT):
                    values["idle_mask"] |= QUEST_BIT
                if bits in (None, 18, 19) and values["idle_mask"] & (ORIGINAL_GAMES | FLAPPY_BIT | QUEST_BIT):
                    values["idle_mask"] |= ASTRES_BIT
                previous_games = ORIGINAL_GAMES | FLAPPY_BIT | QUEST_BIT | ASTRES_BIT
                if bits in (None, 18, 19, 20) and values["idle_mask"] & previous_games:
                    values["idle_mask"] |= FRACTAL_BIT
            if isinstance(values, dict) and values.get("voice", "default") not in self.voices:
                values["voice"] = "default"
            self.options = self.options.update(values, self.voices)
        except (OSError, ValueError):
            self.status["error"] = "Réglages illisibles. Valeurs par défaut utilisées."
            print(self.status["error"], flush=True)

    def start(self):
        self.thread = Thread(target=self.monitor, name="bob-pc", daemon=True)
        self.thread.start()

    def close(self):
        self.stop.set()
        if self.thread:
            self.thread.join(timeout=3)
        self.wake.close()

    def disconnected(self):
        self.wake.pause()
        self.status.update(online=False, microphone=False, speaker=False, alarm=None, alarm_days=0,
                           weekly=False, arcade=False, preview="", idle_animations=False, clock_cat=False,
                           flappy=False, quest=False, astres=False, fractal=False, idle_settings="", automatic="")
        self.idle_sent = None
        self.arcade_request = None
        self.previous_display = None

    def set_options(self, changes):
        with self.lock:
            opts = self.options.update(changes, self.voices)
            models = {opts.recognition} if "recognition" in changes else set()
            if opts.wake_word:
                models.add("whisper-base")
            for name in models:
                if not (self.directory / "models" / name / "model.bin").is_file():
                    raise ValueError(f"Modèle local manquant ({name}).")
            save_json(self.settings_path, {**asdict(opts), "idle_mask_bits": len(ANIMATIONS)})
            if self.options.memory != opts.memory:
                self.memory_revision += 1
            self.options = opts

    def snapshot(self):
        return {"options": asdict(self.options), "status": dict(self.status), "voices": self.voices,
                "animations": ANIMATIONS,
                "wake": self.wake.listening, "wake_error": self.wake.error,
                "models": [m for m in RECOGNIZERS if (self.directory / "models" / m / "model.bin").is_file()]}

    def request_face(self, face):
        if face not in FACES:
            raise ValueError("Expression inconnue.")
        with self.lock:
            self.face = (face, time.monotonic() + 8)

    def request_alarm(self, value):
        if isinstance(value, dict):
            if (not self.status.get("weekly") or set(value) != {"days", "time"}
                    or type(value["days"]) is not int or not 1 <= value["days"] <= 127
                    or not isinstance(value["time"], str)
                    or not re.fullmatch(r"(?:[01][0-9]|2[0-3]):[0-5][0-9]", value["time"])):
                raise ValueError("Jours ou heure de réveil incorrects.")
            hour, minute = map(int, value["time"].split(":"))
            value = (value["days"], hour * 60 + minute)
        elif type(value) is not int or (value and not time.time() + 2 < value <= time.time() + 48 * 3600):
            raise ValueError("Choisis un horaire futur dans les 48 heures.")
        with self.lock:
            if not self.status["online"] or self.status.get("alarm_pending"):
                raise ValueError("Bob est indisponible ou une demande est déjà en cours.")
            self.alarm_request = value
            self.status.update(alarm_pending=True, alarm_error="")

    def read_alarm(self, device):
        alarm = device.alarm_status()
        self.status.update(alarm=int(alarm.timestamp()) if alarm else 0, alarm_days=device.alarm_days)
        return alarm

    def sync_alarm(self, device, timezone):
        with self.lock:
            value, self.alarm_request = self.alarm_request, None
        try:
            if isinstance(value, tuple):
                alarm = device.set_weekly(*value)
                self.status.update(alarm=int(alarm.timestamp()), alarm_days=device.alarm_days)
            else:
                if value == 0:
                    device.cancel_alarm()
                elif value is not None:
                    device.set_alarm(datetime.fromtimestamp(value, timezone))
                self.read_alarm(device)
            self.status["alarm_error"] = ""
        except (RuntimeError, OSError):
            self.status.update(alarm_error="Lecture ou réglage de l’alarme impossible.")
            raise
        finally:
            with self.lock:
                self.status["alarm_pending"] = self.alarm_request is not None

    def request_arcade(self, game):
        extended = self.status.get("idle_animations") and any(game == name for name, _ in ANIMATIONS)
        if ((game == "cat" and not self.status.get("clock_cat"))
                or (game in ("flappy", "quest", "astres", "fractal") and not self.status.get(game))):
            raise ValueError("Animation indisponible.")
        if not (game in ARCADE or extended) or not self.status["online"] or not self.status.get("arcade"):
            raise ValueError("Animation indisponible.")
        with self.lock:
            self.arcade_request = (game, time.monotonic() + 8)

    def in_meeting(self, mic_active):
        now = time.monotonic()
        if mic_active:
            self.quiet_until = now + 1.5
        return self.options.meeting and now < self.quiet_until

    def display(self, device, idle):
        if not device.companion_supported:
            return
        profile = self.options.display()
        if profile != self.previous_display:
            device.send(profile)
            self.previous_display = profile
        if self.status.get("idle_animations"):
            settings = self.options.idle_settings(self.status.get("clock_cat"), self.status.get("flappy"),
                                                  self.status.get("quest"), self.status.get("astres"),
                                                  self.status.get("fractal"))
            # Keep the audio loop non-blocking. Only retry if the board has not echoed the settings.
            if settings != self.idle_sent or (self.status.get("idle_settings") != settings
                                              and time.monotonic() >= self.idle_retry):
                device.send("companion idle " + settings)
                self.idle_sent = settings
                self.idle_retry = time.monotonic() + 2
        if self.arcade_request and (idle or self.arcade_request[0] == "stop"):
            with self.lock:
                game, expiry = self.arcade_request
                self.arcade_request = None
            if time.monotonic() < expiry:
                device.send("companion arcade " + game)
        if idle and self.face:
            with self.lock:
                face, expiry = self.face
                self.face = None
            if time.monotonic() < expiry:
                device.send("companion face " + face)

    def monitor(self):
        # Never launch a subprocess or scan /proc from the serial thread.
        while not self.stop.is_set():
            if self.options.reactions:
                try:
                    self.check_desktop()
                    self.status["monitor_error"] = ""
                except (OSError, ValueError, KeyError, TypeError):
                    self.status["monitor_error"] = "Données du PC indisponibles."
            self.stop.wait(4)

    def check_desktop(self):
        gpu, temperature = gpu_load()
        self.status.update(gpu=gpu, temperature=temperature, ram=ram_percent())
        job = read_json(self.directory / "task.json", {})
        now = time.time()
        if job and job != self.last_job and 0 <= now - job["time"] <= 8:
            self.last_job = job
            self.request_face(job["face"])
            return
        if now - self.last_load_face < 30:
            return
        if gpu is not None and gpu >= 85:
            self.request_face("hot")
        else:
            for path in Path("/proc").glob("[0-9]*/comm"):
                try:
                    command = path.read_text(encoding="utf-8", errors="replace").strip()
                except OSError:
                    continue
                if command in {"cc1", "cc1plus", "clang", "rustc", "javac", "nvcc", "ninja", "arduino-cli"}:
                    self.request_face("work")
                    break
            else:
                return
        self.last_load_face = now

    def preferences(self):
        if not self.options.memory:
            return []
        entries = read_json(self.memory_path, [])
        if not isinstance(entries, list) or not all(isinstance(s, str) and len(s) <= 120 for s in entries):
            raise ValueError("Mémoire locale invalide.")
        return entries[-6:]

    def forget(self):
        with self.lock:
            self.memory_path.unlink(missing_ok=True)
            self.memory_revision += 1

    def memory_command(self, text):
        en = self.language.code == "en"
        utterance = text.strip().rstrip(".!?").strip()
        match = re.fullmatch(r"(?:bob[, ]+)?(?:remember that|souviens[- ]toi que|retiens que)\s+(.+)", utterance, re.I)
        clear = re.fullmatch(r"(?:forget my preferences|oublie mes préférences|efface ta mémoire)", utterance, re.I)
        read = re.fullmatch(r"(?:what do you remember about me|que sais[- ]tu de moi)", utterance, re.I)
        if not (match or clear or read):
            return None
        if clear:
            self.forget()
            return "Preferences cleared." if en else "Préférences effacées."
        if not self.options.memory:
            return "Memory is off." if en else "La mémoire est désactivée."
        with self.lock:
            entries = self.preferences()
            if read:
                return ". ".join(entries) or ("No preferences saved." if en else "Aucune préférence enregistrée.")
            fact = match[1]
            if len(fact) > 120 or re.search(r"mot de passe|password|token|secret|clé api|api key|code pin", fact, re.I):
                return "I can't store that." if en else "Je ne peux pas mémoriser cela."
            entries = [item for item in entries if item != fact] + [fact]
            save_json(self.memory_path, entries[-6:])
        return "I'll remember that." if en else "Je m’en souviendrai."
