"""Check bounded background restoration with five owned, delayed HTTP pages."""
import argparse
import ctypes as c
from ctypes import wintypes as w
import json
import os
from pathlib import Path
import sqlite3
import subprocess
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

from benchmark_tree import close, k, SystemMemory, title, u, windows
from restore_http_error import wait

u.GetPropW.argtypes = [w.HWND, w.LPCWSTR]
u.GetPropW.restype = c.c_void_p


def check_count(hwnd, expected):
    deadline = time.monotonic() + 3
    while time.monotonic() < deadline:
        encoded = u.GetPropW(hwnd, "NORT.TestBookmarkChecks")
        if encoded and encoded - 1 == expected:
            return
        if encoded and encoded - 1 > expected:
            break
        time.sleep(.025)
    raise RuntimeError(f"Expected {expected} accepted bookmark lookup(s), observed {None if not encoded else encoded - 1}")


class Page(BaseHTTPRequestHandler):
    lock = threading.Lock()
    active = 0
    peak = 0
    completed = set()

    def do_GET(self):
        if self.path not in {f"/{i}" for i in range(5)}:
            self.send_response(204)
            self.end_headers()
            return
        with self.lock:
            Page.active += 1
            Page.peak = max(Page.peak, Page.active)
        try:
            time.sleep(.25)
            body = f"<!doctype html><title>Serial fixture {self.path[1:]}</title><p>Owned test page</p>".encode()
            self.send_response(200)
            self.send_header("Content-Type", "text/html")
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)
            with self.lock:
                Page.completed.add(self.path)
        finally:
            with self.lock:
                Page.active -= 1

    def log_message(self, *_):
        pass


def run(exe, root):
    exe = exe.resolve(strict=True)
    root = root.resolve()
    if root.exists():
        raise RuntimeError("Preserve existing data: fixture root must be new")
    memory = SystemMemory()
    memory.length = c.sizeof(memory)
    if not k.GlobalMemoryStatusEx(c.byref(memory)) or memory.available < max(memory.total // 4, 512 << 20):
        raise RuntimeError("Serial restore fixture requires normal memory headroom; no system pressure is induced")
    profile = root / "storage" / "NORT Browser"
    profile.mkdir(parents=True)
    (profile / "profiles.ini").write_text("[Language]\ndefault=en\n[Welcome]\nState=complete\n", encoding="utf-16")
    env = dict(os.environ, NORT_TEST_STORAGE_ROOT=str(root / "storage"), NORT_TEST_TEMPORARY_CEF="0")
    proc = subprocess.Popen([str(exe)], cwd=exe.parent, env=env)
    try:
        wait(proc, "NORT Home")
    finally:
        if proc.poll() is None:
            close(proc)
    with ThreadingHTTPServer(("127.0.0.1", 0), Page) as server:
        threading.Thread(target=server.serve_forever, daemon=True).start()
        urls = [f"http://127.0.0.1:{server.server_port}/{i}" for i in range(5)]
        with sqlite3.connect(profile / "browser.sqlite3") as db:
            session = json.dumps({"urls": urls, "titles": ["Saved fixture"] * 5, "active": 2})
            options = json.dumps({"mode": 1, "excluded": ["127.0.0.1"], "game_sense": False})
            db.execute("INSERT INTO session_snapshots VALUES('current',?) ON CONFLICT(slot) DO UPDATE SET payload=excluded.payload", (session,))
            db.execute("INSERT INTO feather_options VALUES(1,?) ON CONFLICT(id) DO UPDATE SET payload=excluded.payload", (options,))
        proc = subprocess.Popen([str(exe)], cwd=exe.parent, env=env)
        try:
            hwnd = wait(proc, "Serial fixture 2")
            deadline = time.monotonic() + 30
            while time.monotonic() < deadline:
                with Page.lock:
                    done = len(Page.completed) == 5 and Page.active == 0
                if done:
                    break
                if proc.poll() is not None:
                    raise RuntimeError("Owned browser exited during background restore")
                time.sleep(.05)
            if not done or Page.peak != 1 or title(hwnd) != "NORT Browser | Serial fixture 2":
                raise RuntimeError(f"Serial restore failed: completed={len(Page.completed)}, peak={Page.peak}, active_selection_preserved={title(hwnd) == 'NORT Browser | Serial fixture 2'}")
            # Restoring four background views must not re-query the active URL.
            check_count(hwnd, 1)
            if not u.PostMessageW(hwnd, 0x8001, 2, 0):
                raise RuntimeError("Could not select a loaded fixture")
            wait(proc, "Serial fixture 3")
            check_count(hwnd, 2)
            if not u.PostMessageW(hwnd, 0x8001, 3, 0):
                raise RuntimeError("Could not return to the active fixture")
            wait(proc, "Serial fixture 2")
            check_count(hwnd, 3)
        finally:
            if proc.poll() is None:
                close(proc)
            server.shutdown()
        with sqlite3.connect(profile / "browser.sqlite3") as db:
            saved = json.loads(db.execute("SELECT payload FROM session_snapshots WHERE slot='current'").fetchone()[0])
            if saved["urls"] != urls or saved["active"] != 2:
                raise RuntimeError("Background restore lost URL order or active selection")
        print("Five excluded fixtures: one HTTP request in flight, one active bookmark lookup; switching URLs queries again; selection/session retained")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--root", type=Path, required=True)
    args = parser.parse_args()
    run(args.exe, args.root)
