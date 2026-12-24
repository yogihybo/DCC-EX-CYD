"""Runs the web pages on this computer, without a throttle.

    python emulators/throttle_server_emulator.py [port] [data folder]

Mirrors src/core/ThrottleServer.cpp. Locos and so on are kept in the data folder
(default: sd/, which git ignores), and editing is always on.
"""
import json
import os
import re
import sys
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WWW_DIR = os.path.join(REPO_ROOT, "data", "www")

DATA_FILE = re.compile(r"^/(groups|(locos|fns|consists)/(?!builtin-)[A-Za-z0-9_-]{1,24})\.json$")
UPLOAD_MAX = 32768


class ThrottleHandler(SimpleHTTPRequestHandler):
    data_dir = os.path.join(REPO_ROOT, "sd")
    editing = True
    cs_connected = True
    cs = {"ssid": "my_ssid", "server": "dccex", "port": 2560}

    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=WWW_DIR, **kwargs)

    def end_headers(self):
        self.send_header("Cache-Control", "no-store")
        super().end_headers()

    def reply(self, status, body=b"", content_type="application/json"):
        if not isinstance(body, bytes):
            body = json.dumps(body).encode()
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def data_path(self, path):
        return os.path.join(self.data_dir, path.lstrip("/"))

    def list_files(self, path):
        folder, items = self.data_path(path), []
        for name in os.listdir(folder) if os.path.isdir(folder) else []:
            file = f"{path}/{name}"
            if not DATA_FILE.match(file):
                continue
            with open(self.data_path(file), encoding="utf8") as f:
                data = json.load(f)
            item = {"file": file, "name": data.get("name", "")}
            if path == "/locos":
                functions = data.get("functions")
                item["functions"] = "custom" if isinstance(functions, list) else functions or ""
            elif path == "/consists":
                item["members"] = [m["address"] for m in data.get("members", [])]
            items.append(item)
        return items

    def do_GET(self):
        path = urlparse(self.path).path
        if path == "/status":
            return self.reply(200 if self.editing else 403, b"1" if self.cs_connected else b"0", "text/plain")
        if path in ("/", "/index.html"):
            self.path = "/app.html" if self.editing else "/off.html"
            return super().do_GET()

        is_list = path in ("/locos", "/fns", "/consists")
        if is_list or path == "/cs" or DATA_FILE.match(path):
            if not self.editing:
                return self.reply(403)
            if is_list:
                return self.reply(200, self.list_files(path))
            if path == "/cs":
                return self.reply(200, {**self.cs, "has_password": True,
                                        "version": "v0.0.0", "free_ram": 999, "ip": "127.0.0.1",
                                        "station": {"version": "5.4.0", "board": "MEGA", "shield": "STANDARD_MOTOR_SHIELD",
                                                    "build": "9db6d36"}})
            if not os.path.exists(self.data_path(path)):
                return self.reply(404)
            with open(self.data_path(path), "rb") as f:
                return self.reply(200, f.read())
        super().do_GET()

    def do_PUT(self):
        path = urlparse(self.path).path
        body = self.rfile.read(int(self.headers.get("Content-Length", 0)))
        if not self.editing:
            return self.reply(403)
        if path == "/cs":
            new = json.loads(body)
            if not new.get("ssid") or not new.get("server") or not new.get("port"):
                return self.reply(400)
            type(self).cs = {k: new[k] for k in ("ssid", "server", "port")}
            return self.reply(204)
        if not DATA_FILE.match(path):
            return self.reply(404)
        if not body or len(body) > UPLOAD_MAX:
            return self.reply(413 if body else 400)
        os.makedirs(os.path.dirname(self.data_path(path)), exist_ok=True)
        with open(self.data_path(path), "wb") as f:
            f.write(body)
        self.reply(204)

    def do_DELETE(self):
        path = urlparse(self.path).path
        if not self.editing:
            return self.reply(403)
        if not DATA_FILE.match(path) or not os.path.exists(self.data_path(path)):
            return self.reply(404)
        os.unlink(self.data_path(path))
        self.reply(204)


if __name__ == "__main__":
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8000
    if len(sys.argv) > 2:
        ThrottleHandler.data_dir = os.path.abspath(sys.argv[2])
    print(f"Throttle emulator: http://localhost:{port}  (data in {ThrottleHandler.data_dir})")
    # Only this computer can reach it
    ThreadingHTTPServer(("127.0.0.1", port), ThrottleHandler).serve_forever()
