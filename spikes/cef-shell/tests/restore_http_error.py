"""Restore owned HTTP error pages without leaving their tabs stuck restoring.

Uses synthetic loopback pages and a new storage root; never personal profiles.
"""
import argparse
import ctypes as c
import json
import os
from pathlib import Path
import sqlite3
import subprocess
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

from benchmark_tree import close, title, u, windows


class Page(BaseHTTPRequestHandler):
    def do_GET(self):
        code = int(self.path[1:]) if self.path in ("/404", "/503") else 200
        body = f"<!doctype html><title>Restore fixture {code}</title><h1>HTTP {code}</h1>".encode()
        self.send_response(code)
        self.send_header("Content-Type", "text/html")
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *_):
        pass


def wait(proc, expected):
    deadline = time.monotonic() + 30
    while time.monotonic() < deadline:
        if proc.poll() is not None:
            raise RuntimeError("Owned browser exited during restore")
        for hwnd in windows(proc.pid):
            if title(hwnd) == "NORT Browser | " + expected and u.IsWindowEnabled(u.GetDlgItem(hwnd, 110)):
                return hwnd
        time.sleep(.05)
    raise RuntimeError("Restored page did not leave the restoring state")


def run(exe, root):
    exe = exe.resolve(strict=True)
    root = root.resolve()
    if root.exists():
        raise RuntimeError("Preserve existing data: fixture root must be new")
    root.mkdir(parents=True)
    with ThreadingHTTPServer(("127.0.0.1", 0), Page) as server:
        threading.Thread(target=server.serve_forever, daemon=True).start()
        try:
            for code in (404, 503):
                storage = root / str(code)
                profile = storage / "NORT Browser"
                profile.mkdir(parents=True)
                (profile / "profiles.ini").write_text("[Language]\ndefault=en\n[Welcome]\nState=complete\n", encoding="utf-16")
                env = dict(os.environ, NORT_TEST_STORAGE_ROOT=str(storage), NORT_TEST_TEMPORARY_CEF="0")
                proc = subprocess.Popen([str(exe)], cwd=exe.parent, env=env)
                try:
                    wait(proc, "NORT Home")
                finally:
                    if proc.poll() is None:
                        close(proc)
                urls = [f"http://127.0.0.1:{server.server_port}/{path}" for path in ("200", str(code), "200")]
                with sqlite3.connect(profile / "browser.sqlite3") as db:
                    payload = json.dumps({"urls": urls, "titles": ["Saved title"] * 3, "active": 1})
                    db.execute("INSERT INTO session_snapshots VALUES('current',?) ON CONFLICT(slot) DO UPDATE SET payload=excluded.payload", (payload,))
                proc = subprocess.Popen([str(exe)], cwd=exe.parent, env=env)
                try:
                    hwnd = wait(proc, f"Restore fixture {code}")
                    strip = u.GetDlgItem(hwnd, 105)
                    count = c.c_size_t()
                    if not u.SendMessageTimeoutW(strip, 0x1304, 0, 0, 2, 1000, c.byref(count)) or count.value != 3:
                        raise RuntimeError("Restore lost tab metadata")
                    if not u.PostMessageW(hwnd, 0x8001, 2, 0):
                        raise RuntimeError("Could not select adjacent tab")
                    wait(proc, "Restore fixture 200")
                    if not u.PostMessageW(hwnd, 0x8001, 3, 0):
                        raise RuntimeError("Could not return to HTTP error tab")
                    wait(proc, f"Restore fixture {code}")
                finally:
                    if proc.poll() is None:
                        close(proc)
                with sqlite3.connect(profile / "browser.sqlite3") as db:
                    saved = json.loads(db.execute("SELECT payload FROM session_snapshots WHERE slot='current'").fetchone()[0])
                    if saved["urls"] != urls or saved["active"] != 1:
                        raise RuntimeError("HTTP error restore lost URLs, order or selection")
                print(f"HTTP {code}: restore completed, adjacent selection and persistence passed")
        finally:
            server.shutdown()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--root", type=Path, required=True)
    args = parser.parse_args()
    run(args.exe, args.root)
