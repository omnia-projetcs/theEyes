"""Poll Bob's message sources and keep undelivered counts across restarts."""

from contextlib import closing, suppress
from dataclasses import dataclass
import hashlib
from http.client import HTTPException
import imaplib
import json
import os
import re
import sqlite3
import ssl
from threading import Event, Thread
import time
from typing import Callable
from urllib import error, parse, request


TIMEOUT = 8


class NotificationError(RuntimeError):
    """An error safe to report without exposing provider responses."""


def read_env(path):
    values = {}
    try:
        lines = path.read_text(encoding="utf-8-sig").splitlines()
    except FileNotFoundError:
        return values
    except UnicodeError as exc:
        raise NotificationError("Le fichier .env doit être encodé en UTF-8.") from exc

    for number, line in enumerate(lines, start=1):
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        key, separator, raw = line.removeprefix("export ").partition("=")
        key, raw = key.strip(), raw.strip()
        if not separator or not re.fullmatch(r"[A-Za-z_][A-Za-z_0-9]*", key):
            raise NotificationError(f"Affectation invalide dans .env à la ligne {number}.")
        if raw.startswith(("'", '"')):
            quoted = re.fullmatch(r"(['\"])(.*?)\1\s*(?:#.*)?", raw)
            if not quoted:
                raise NotificationError(f"Valeur entre guillemets invalide dans .env à la ligne {number}.")
            values[key] = quoted[2]
        else:
            values[key] = "" if raw.startswith("#") else re.split(r"\s+#", raw, maxsplit=1)[0].rstrip()
    return values


@dataclass(frozen=True)
class Cursor:
    message_id: int
    generation: int = 0


@dataclass(frozen=True)
class Source:
    key: str
    name: str
    poll: Callable[[Cursor | None], tuple[Cursor, int]]


def poll_imap(host, port, user, password, cursor):
    try:
        mailbox = imaplib.IMAP4_SSL(host, port, ssl_context=ssl.create_default_context(), timeout=TIMEOUT)
    except (OSError, imaplib.IMAP4.error) as exc:
        raise NotificationError("Connexion IMAP/TLS impossible.") from exc

    try:
        mailbox.login(user, password)
        status, _ = mailbox.select("INBOX", readonly=True)
        if status != "OK":
            raise NotificationError("Accès à la boîte de réception IMAP impossible.")
        validity = mailbox.response("UIDVALIDITY")[1][0]
        next_uid = mailbox.response("UIDNEXT")[1][0]
        if not validity:
            raise NotificationError("Le serveur IMAP n’a pas fourni l’identifiant de la boîte.")
        generation = int(validity)
        last_uid = cursor.message_id if cursor and cursor.generation == generation else None
        upper = int(next_uid) - 1 if next_uid else None
        if last_uid is None:
            if upper is not None:
                return Cursor(upper, generation), 0
            criterion = ("ALL",)
        else:
            if upper is not None and upper <= last_uid:
                return cursor, 0
            criterion = ("UID", f"{last_uid + 1}:{upper if upper is not None else '*'}")

        status, data = mailbox.uid("SEARCH", None, *criterion)
        if status != "OK":
            raise NotificationError("Recherche des nouveaux e-mails impossible.")
        ids = [int(value) for value in (data[0] or b"").split()]
        if last_uid is None:
            return Cursor(max(ids, default=0), generation), 0
        # An open range ending in * can include the last message even if its UID is too low.
        newest = upper if upper is not None else max(ids, default=last_uid)
        return Cursor(max(last_uid, newest), generation), sum(uid > last_uid for uid in ids)
    except (OSError, imaplib.IMAP4.error, ValueError) as exc:
        raise NotificationError("Vérification IMAP impossible. Vérifie l’accès IMAP et les identifiants.") from exc
    finally:
        with suppress(OSError, imaplib.IMAP4.error):
            mailbox.shutdown()


class Discord:
    def __init__(self, token):
        self.token = token
        self.retry_at = 0

    def page(self, channel, limit, before):
        if time.monotonic() < self.retry_at:
            raise NotificationError("Limite de l’API Discord atteinte, nouvelle tentative différée.")
        params = {"limit": limit}
        if before is not None:
            params["before"] = before
        url = f"https://discord.com/api/v10/channels/{channel}/messages?{parse.urlencode(params)}"
        query = request.Request(url, headers={"User-Agent": "DiscordBot (http://localhost/theEyes, 1.0)"})
        query.add_unredirected_header("Authorization", f"Bot {self.token}")
        try:
            with request.urlopen(query, timeout=TIMEOUT) as response:
                data = json.load(response)
            return [int(message["id"]) for message in data]
        except error.HTTPError as exc:
            with exc:
                if exc.code == 429:
                    try:
                        delay = float(exc.headers.get("Retry-After", "60"))
                    except ValueError:
                        delay = 60
                    self.retry_at = time.monotonic() + max(1, delay)
                    raise NotificationError("Limite de l’API Discord atteinte, nouvelle tentative différée.") from exc
                raise NotificationError(f"Discord a répondu HTTP {exc.code}. Vérifie le jeton et l’accès au salon.") from exc
        except (OSError, HTTPException, KeyError, TypeError, ValueError) as exc:
            raise NotificationError("Impossible de récupérer les messages Discord.") from exc

    def poll(self, channel, cursor):
        if cursor is None:
            return Cursor(max(self.page(channel, 1, None), default=0)), 0

        last_id = cursor.message_id
        newest = last_id
        before = None
        count = 0
        while True:
            ids = self.page(channel, 100, before)
            if not ids:
                break
            oldest = min(ids)
            if before is not None and max(ids) >= before:
                raise NotificationError("Pagination Discord incohérente.")
            newest = max(newest, max(ids))
            count += sum(message_id > last_id for message_id in ids)
            if len(ids) < 100 or oldest <= last_id:
                break
            before = oldest
        return Cursor(newest), count


def configure(values):
    sources = []
    problems = []

    def get(key, default=""):
        return os.environ.get(key, values.get(key, default))

    try:
        interval = int(get("BOB_NOTIFICATION_INTERVAL", "60"))
        if interval < 15:
            raise ValueError
    except ValueError:
        interval = 60
        problems.append("BOB_NOTIFICATION_INTERVAL doit être un entier d’au moins 15 secondes. Délai utilisé : 60 secondes.")

    host, user, password = (get(f"BOB_IMAP_{field}") for field in ("HOST", "USER", "PASSWORD"))
    if any((host, user, password)):
        if not all((host, user, password)):
            problems.append("Renseigne BOB_IMAP_HOST, BOB_IMAP_USER et BOB_IMAP_PASSWORD pour activer les e-mails.")
        else:
            try:
                port = int(get("BOB_IMAP_PORT", "993"))
                if not 1 <= port <= 65535:
                    raise ValueError
            except ValueError:
                problems.append("BOB_IMAP_PORT doit être un entier compris entre 1 et 65535.")
            else:
                identity = hashlib.sha256(f"{host.lower()}\0{port}\0{user}".encode()).hexdigest()
                sources.append(Source(f"imap:{identity}", "IMAP", lambda cursor: poll_imap(host, port, user, password, cursor)))

    token = get("BOB_DISCORD_BOT_TOKEN")
    channels = get("BOB_DISCORD_CHANNEL_IDS")
    if token or channels:
        channel_ids = [channel.strip() for channel in channels.split(",") if channel.strip()]
        if not token or not channel_ids or any(not re.fullmatch(r"[1-9][0-9]{0,19}", channel) for channel in channel_ids):
            problems.append("Renseigne BOB_DISCORD_BOT_TOKEN et les identifiants numériques BOB_DISCORD_CHANNEL_IDS.")
        else:
            discord = Discord(token)
            for channel in dict.fromkeys(channel_ids):
                sources.append(Source(f"discord:{channel}", f"Discord {channel}", lambda cursor, channel=channel: discord.poll(channel, cursor)))
    return sources, interval, problems


class Notifications:
    def __init__(self, sources, interval, path):
        self.sources = sources
        self.interval = interval
        self.path = path
        self.stop = Event()
        with closing(sqlite3.connect(path)) as db, db:
            db.execute("""
                CREATE TABLE IF NOT EXISTS checkpoints (
                    source TEXT PRIMARY KEY, message_id TEXT NOT NULL,
                    generation INTEGER NOT NULL, pending INTEGER NOT NULL
                )
            """)

    def start(self):
        Thread(target=self.run, name="bob-notifications", daemon=True).start()

    def poll(self, source):
        with closing(sqlite3.connect(self.path)) as db:
            row = db.execute("SELECT message_id, generation FROM checkpoints WHERE source = ?", (source.key,)).fetchone()
            previous = Cursor(int(row[0]), row[1]) if row else None
            cursor, count = source.poll(previous)
            if cursor == previous and not count:
                return
            with db:
                db.execute("""
                    INSERT INTO checkpoints VALUES (?, ?, ?, ?)
                    ON CONFLICT(source) DO UPDATE SET
                        message_id = excluded.message_id, generation = excluded.generation,
                        pending = pending + excluded.pending
                    WHERE checkpoints.message_id = ? AND checkpoints.generation = ?
                """, (source.key, str(cursor.message_id), cursor.generation, count,
                      str(previous.message_id) if previous else None, previous.generation if previous else None))

    def run(self):
        last_errors = {}
        while not self.stop.is_set():
            for source in self.sources:
                if self.stop.is_set():
                    return
                try:
                    self.poll(source)
                except (NotificationError, sqlite3.Error) as exc:
                    explanation = str(exc) if isinstance(exc, NotificationError) else "État local indisponible."
                    if explanation != last_errors.get(source.key):
                        print(f"Notifications {source.name} : {explanation}", flush=True)
                        last_errors[source.key] = explanation
                else:
                    if last_errors.pop(source.key, None):
                        print(f"Notifications {source.name} : vérification rétablie.", flush=True)
            self.stop.wait(self.interval)

    def pending(self):
        keys = [source.key for source in self.sources]
        placeholders = ",".join("?" for _ in keys)
        with closing(sqlite3.connect(self.path, timeout=0.1)) as db:
            return dict(db.execute(f"SELECT source, pending FROM checkpoints WHERE pending > 0 AND source IN ({placeholders})", keys))

    def acknowledge(self, pending):
        with closing(sqlite3.connect(self.path, timeout=0.1)) as db, db:
            db.executemany("UPDATE checkpoints SET pending = pending - ? WHERE source = ?",
                           ((count, source) for source, count in pending.items()))


def announcement(pending, language="fr"):
    emails = sum(count for source, count in pending.items() if source.startswith("imap:"))
    messages = sum(count for source, count in pending.items() if source.startswith("discord:"))
    parts = []
    if language == "en":
        if emails:
            parts.append("one new email" if emails == 1 else f"{emails} new emails")
        if messages:
            parts.append("one new Discord message" if messages == 1 else f"{messages} new Discord messages")
        return "You have " + " and ".join(parts) + "."
    if emails:
        parts.append("un nouveau mail" if emails == 1 else f"{emails} nouveaux mails")
    if messages:
        parts.append("un nouveau message Discord" if messages == 1 else f"{messages} nouveaux messages Discord")
    return "Tu as " + " et ".join(parts) + "."
