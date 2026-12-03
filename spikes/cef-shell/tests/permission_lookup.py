"""Old stored BLOCK survives a 5,000-site profile in the real CEF callback.

Synthetic loopback geolocation request only. Never grants a permission, reads
location, clicks consent UI, or touches a personal profile. A native prompt or
an unavailable CEF permission path is a failure, not a bypassed test.
"""
import argparse
import ctypes as c
from ctypes import wintypes as w
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import os
from pathlib import Path
import sqlite3
import subprocess
import threading
import time

from benchmark_tree import close, title, u, windows

u.GetPropW.argtypes = [w.HWND, w.LPCWSTR]
u.GetPropW.restype = w.HANDLE
u.IsWindowEnabled.argtypes = [w.HWND]


def close_owned_browser(proc):
    # A regression may have opened a native consent prompt. Never interact
    # with that prompt, even to dismiss it during cleanup; retain it for review.
    owned = windows(proc.pid)
    if owned and not u.IsWindowEnabled(owned[0]):
        raise RuntimeError("Consent UI blocked the fixture; owned browser retained for inspection")
    close(proc)


class Page(BaseHTTPRequestHandler):
    def do_GET(self):
        body = b"""<!doctype html><meta charset=utf-8><title>Permission fixture pending</title>
<script>
if (!navigator.geolocation) document.title = 'Permission fixture unavailable';
else navigator.geolocation.getCurrentPosition(
  () => document.title = 'Permission fixture UNSAFE grant',
  error => document.title = error.code === 1 ? 'Permission fixture denied' : 'Permission fixture error',
  {timeout: 10000, maximumAge: 0});
</script>"""
        self.send_response(200)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *_):
        pass


def wait(proc, expected):
    until = time.monotonic() + 30
    while time.monotonic() < until:
        if proc.poll() is not None:
            raise RuntimeError("Owned permission fixture browser exited")
        for hwnd in windows(proc.pid):
            if title(hwnd) == "NORT Browser | " + expected:
                return hwnd
        time.sleep(.05)
    raise RuntimeError("Permission fixture did not reach expected state; no consent UI was automated")


def run(exe, root, connected):
    exe = exe.resolve(strict=True)
    root = root.resolve()
    if root.exists():
        raise RuntimeError("Fixture root must be new; existing data is preserved")
    profile = root / ("NORT Connected" if connected else "NORT Browser")
    profile.mkdir(parents=True)
    (profile / "profiles.ini").write_text(
        "[Language]\ndefault=en\n[Welcome]\nState=complete\n", encoding="utf-16")
    env = dict(os.environ, NORT_TEST_STORAGE_ROOT=str(root), NORT_TEST_TEMPORARY_CEF="0",
               NORT_CONNECTED="1" if connected else "0")
    proc = subprocess.Popen([str(exe)], cwd=exe.parent, env=env)
    try:
        wait(proc, "NORT Home")
    finally:
        if proc.poll() is None:
            close_owned_browser(proc)
    with sqlite3.connect(profile / "browser.sqlite3") as db:
        db.execute("INSERT INTO site_permissions(host,location,updated_at) VALUES('127.0.0.1',2,0)")
        db.executemany("INSERT INTO site_permissions(host,updated_at) VALUES(?,?)",
                       [(f"synthetic-{i}.example", i + 1) for i in range(4999)])
        latest = db.execute("SELECT host FROM site_permissions ORDER BY updated_at DESC LIMIT 2048").fetchall()
        if ("127.0.0.1",) in latest:
            raise RuntimeError("Fixture BLOCK must be outside the old startup cache")
    with ThreadingHTTPServer(("127.0.0.1", 0), Page) as server:
        threading.Thread(target=server.serve_forever, daemon=True).start()
        try:
            proc = subprocess.Popen([str(exe), f"http://127.0.0.1:{server.server_port}/"],
                                    cwd=exe.parent, env=env)
            try:
                hwnd = wait(proc, "Permission fixture denied")
                if not u.GetPropW(hwnd, "NORT.TestPermissionLookups"):
                    raise RuntimeError("No authoritative permission lookup ran; denial alone is insufficient")
                if not u.GetPropW(hwnd, "NORT.TestStoredPermissionBlock"):
                    raise RuntimeError("Denial was not attributed to the stored BLOCK")
                print("5,000-site profile: oldest BLOCK resolved by exact async lookup; CEF denied geolocation")
            finally:
                if proc.poll() is None:
                    close_owned_browser(proc)
        finally:
            server.shutdown()
    with sqlite3.connect(profile / "browser.sqlite3") as db:
        if db.execute("SELECT location FROM site_permissions WHERE host='127.0.0.1'").fetchone() != (2,):
            raise RuntimeError("Stored BLOCK was mutated")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--root", type=Path, required=True)
    parser.add_argument("--connected", action="store_true")
    args = parser.parse_args()
    run(args.exe, args.root, args.connected)
