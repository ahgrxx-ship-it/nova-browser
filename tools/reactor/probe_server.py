#!/usr/bin/env python3
"""Static server + result sink for the NORT codec probe.

GET  /<file>      -> serves files from this directory
GET  /save?d=...  -> appends decoded result text to probe-result.txt
"""
import os
import urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

HERE = os.path.dirname(os.path.abspath(__file__))
RESULT = os.path.join(HERE, "probe-result.txt")


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):  # quiet
        pass

    def do_GET(self):
        parsed = urllib.parse.urlparse(self.path)
        if parsed.path == "/save":
            q = urllib.parse.parse_qs(parsed.query)
            data = q.get("d", [""])[0]
            import time
            with open(RESULT, "a", encoding="utf-8") as f:
                f.write(time.strftime("%H:%M:%S") + " " + data + "\n")
            body = b"ok"
            self.send_response(200)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Access-Control-Allow-Origin", "*")
            self.end_headers()
            self.wfile.write(body)
            return
        name = urllib.parse.unquote(parsed.path.lstrip("/")) or "codec-probe.html"
        full = os.path.normpath(os.path.join(HERE, name))
        if not full.startswith(HERE) or not os.path.isfile(full):
            self.send_error(404)
            return
        with open(full, "rb") as f:
            data = f.read()
        self.send_response(200)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)


if __name__ == "__main__":
    ThreadingHTTPServer(("127.0.0.1", 8977), Handler).serve_forever()
