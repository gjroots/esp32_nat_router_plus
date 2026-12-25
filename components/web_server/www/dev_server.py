#!/usr/bin/env python3
"""Minimal local dev server for testing the static web UI without an ESP32."""

import http.server
import socketserver
from pathlib import Path
from urllib.parse import urlparse

WWW_DIR = Path(__file__).resolve().parent / "html"
ROUTES = {
    "/": "/index.html",
    "/settings": "/settings.html",
    "/info": "/info.html",
    "/login": "/login.html",
    "/404": "/404.html",
}


class WebUIHandler(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=str(WWW_DIR), **kwargs)

    def translate_path(self, path):
        clean = urlparse(path).path
        if clean.startswith("/data/"):
            clean = "/" + clean[len("/data/"):]
        else:
            clean = ROUTES.get(clean, clean)
        return super().translate_path(clean)

    def do_GET(self):
        if urlparse(self.path).path == "/logout":
            self.send_response(302)
            self.send_header("Location", "/login")
            self.end_headers()
            return
        super().do_GET()

    def do_POST(self):
        clean = urlparse(self.path).path
        if clean == "/login":
            length = int(self.headers.get("Content-Length", "0"))
            _ = self.rfile.read(length) if length > 0 else b""
            body = b'{"ok":true}'
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        super().do_GET()

    def send_error(self, code, message=None, explain=None):
        if code == 404 and (WWW_DIR / "404.html").exists():
            body = (WWW_DIR / "404.html").read_bytes()
            self.send_response(404)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        super().send_error(code, message, explain)


if __name__ == "__main__":
    socketserver.TCPServer.allow_reuse_address = True
    with socketserver.TCPServer(("127.0.0.1", 4000), WebUIHandler) as httpd:
        print("Serving ESP32-NAT Router + Web UI at http://127.0.0.1:4000")
        httpd.serve_forever()
