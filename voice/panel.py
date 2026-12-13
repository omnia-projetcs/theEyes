"""Loopback-only controls. Only the USB thread talks to the device."""

from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
from threading import Thread


ASSETS = {
    "/": ("panel.html", "text/html"),
    "/panel.js": ("panel.js", "text/javascript"),
    "/panel.css": ("panel.css", "text/css"),
    "/arcade.png": ("arcade.png", "image/png"),
}


class PanelHandler(BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
        # Do not log request content or URLs.
        pass

    def send_content(self, code, body, mime="application/json"):
        self.send_response(code)
        self.send_header("Content-Type", mime if mime.startswith("image/") else mime + "; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Content-Security-Policy", "default-src 'self'; frame-ancestors 'none'; base-uri 'none'")
        self.end_headers()
        self.wfile.write(body)

    def json(self, code, value):
        self.send_content(code, json.dumps(value).encode())

    def do_GET(self):
        if self.headers.get("Host") != self.server.authority:
            return self.json(403, {})
        if self.path == "/api/status":
            return self.json(200, self.server.companion.snapshot())
        if self.path == "/favicon.ico":
            return self.send_content(204, b"")
        if self.path not in ASSETS:
            return self.json(404, {})
        name, mime = ASSETS[self.path]
        self.send_content(200, Path(__file__).with_name(name).read_bytes(), mime)

    def do_POST(self):
        host = self.server.authority
        if (self.headers.get("Host") != host or self.headers.get("Origin") != "http://" + host
                or self.headers.get("Content-Type") != "application/json"):
            return self.json(403, {})
        bob = self.server.companion
        try:
            size = int(self.headers.get("Content-Length", "0"))
            if not 0 < size <= 2048:
                return self.json(413, {})
            value = json.loads(self.rfile.read(size))
            if self.path == "/api/settings":
                bob.set_options(value)
            elif self.path == "/api/face":
                bob.request_face(value)
            elif self.path == "/api/alarm":
                bob.request_alarm(value)
            elif self.path == "/api/arcade":
                bob.request_arcade(value)
            elif self.path == "/api/forget" and value is True:
                bob.forget()
            else:
                return self.json(404, {})
        except (ValueError, RecursionError):
            return self.json(400, {"error": "Vérifie le réglage, les modèles installés et la connexion de Bob."})
        except OSError:
            return self.json(500, {"error": "Écriture impossible dans le dossier local."})
        self.json(200, bob.snapshot())


def start_panel(companion, port):
    server = ThreadingHTTPServer(("127.0.0.1", port), PanelHandler)
    server.authority = f"127.0.0.1:{server.server_port}"
    server.companion = companion
    Thread(target=server.serve_forever, name="bob-panel", daemon=True).start()
    print(f"Réglages de Bob sur http://{server.authority}/", flush=True)
    return server
