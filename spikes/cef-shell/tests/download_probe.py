"""Exercise the real Windows download panel, loopback HTTP, and profile database."""
import ctypes as ct
from ctypes import wintypes as w
import hashlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import os
from pathlib import Path
import sqlite3
import subprocess
import sys
import threading
import time


class Handler(BaseHTTPRequestHandler):
    content = bytes(range(256)) * 1024

    def do_GET(self):
        if self.path not in ("/file", "/slow"):
            self.send_error(404)
            return
        slow = self.path == "/slow"
        name = "slow.txt" if slow else "nort-fixture.txt"
        self.send_response(200)
        self.send_header("Content-Type", "application/octet-stream")
        self.send_header("Content-Disposition", f'attachment; filename="{name}"')
        self.send_header("Content-Length", str(len(self.content)))
        self.end_headers()
        try:
            for offset in range(0, len(self.content), 4096):
                self.wfile.write(self.content[offset:offset + 4096])
                if slow:
                    time.sleep(0.12)
        except (ConnectionError, OSError):
            pass  # Canceling the second transfer closes the socket.

    def log_message(self, *_):
        pass


def wait(read, label, seconds=35):
    due = time.monotonic() + seconds
    while time.monotonic() < due:
        result = read()
        if result:
            return result
        time.sleep(0.1)
    raise TimeoutError(label)


def run(package, root):
    root.mkdir(exist_ok=False)
    files = root / "Files"
    files.mkdir()
    original = files / "nort-fixture.txt"
    original.write_bytes(b"keep-existing-file")
    user = ct.WinDLL("user32", use_last_error=True)
    enum_proc = ct.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
    user.EnumWindows.argtypes = [enum_proc, w.LPARAM]
    user.GetWindowThreadProcessId.argtypes = [w.HWND, ct.POINTER(w.DWORD)]
    user.GetDlgItem.argtypes = [w.HWND, ct.c_int]
    user.GetDlgItem.restype = w.HWND
    user.IsWindowVisible.argtypes = user.IsWindowEnabled.argtypes = [w.HWND]
    user.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]
    user.SendMessageTimeoutW.argtypes = [w.HWND, w.UINT, w.WPARAM, ct.c_void_p,
                                         w.UINT, w.UINT, ct.POINTER(ct.c_size_t)]
    env = dict(os.environ, TEMP=str(root), TMP=str(root),
               NORT_TEST_STORAGE_ROOT=str(root / "persistent"), NORT_TEST_TEMPORARY_CEF="1")
    db = root / "persistent" / "NORT Browser" / "browser.sqlite3"
    server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    port = server.server_address[1]
    threading.Thread(target=server.serve_forever, daemon=True).start()
    proc = subprocess.Popen([str(package / "NORT.exe")], cwd=package, env=env)

    def window(control):
        found = []
        @enum_proc
        def inspect(hwnd, _):
            pid = w.DWORD()
            user.GetWindowThreadProcessId(hwnd, ct.byref(pid))
            if (pid.value == proc.pid and user.IsWindowVisible(hwnd)
                    and user.GetDlgItem(hwnd, control)):
                found.append(hwnd)
                return False
            return True
        user.EnumWindows(inspect, 0)
        if proc.poll() is not None:
            raise RuntimeError(f"NORT exited early ({proc.returncode})")
        return next(iter(found), 0)

    def command(hwnd, ident):
        control = user.GetDlgItem(hwnd, ident)
        if not control or not user.IsWindowEnabled(control):
            raise RuntimeError(f"Disabled or missing download test control {ident}")
        if not user.PostMessageW(hwnd, 0x111, ident, control):
            raise ct.WinError(ct.get_last_error())

    def navigate(main, route):
        address = user.GetDlgItem(main, 103)
        value = ct.create_unicode_buffer(f"http://127.0.0.1:{port}/{route}")
        res = ct.c_size_t()
        if not user.SendMessageTimeoutW(address, 0x000C, 0, value, 2, 1000, ct.byref(res)):
            raise RuntimeError("Could not set address")
        command(main, 104)

    def records():
        if not db.is_file():
            return []
        with sqlite3.connect(db, timeout=2) as conn:
            if conn.execute("PRAGMA user_version").fetchone()[0] < 4:
                return []
            return conn.execute("SELECT name,state,size FROM download_records ORDER BY id").fetchall()

    try:
        main = wait(lambda: window(103), "main browser window")
        def ready():
            if not db.is_file():
                return False
            with sqlite3.connect(db, timeout=2) as conn:
                if conn.execute("PRAGMA user_version").fetchone()[0] < 4:
                    return False
                conn.execute("INSERT INTO download_options VALUES(1,?)", (str(files),))
            return True
        wait(ready, "download schema")
        for route in ("file", "slow"):
            navigate(main, route)
            panel = wait(lambda: window(247), "download approval panel")
            wait(lambda: user.IsWindowEnabled(user.GetDlgItem(panel, 247)), "enabled Save action")
            command(panel, 247)
            if route == "file":
                target = files / "nort-fixture (1).txt"
                wait(lambda: target.is_file(), "published download")
                assert hashlib.sha256(target.read_bytes()).digest() == hashlib.sha256(Handler.content).digest()
                zone = Path(str(target) + ":Zone.Identifier").read_bytes()
                assert b"ZoneId=3" in zone or b"ZoneId=4" in zone, "Internet mark absent"
                assert original.read_bytes() == b"keep-existing-file", "existing file overwritten"
                wait(lambda: ("nort-fixture.txt", "complete", len(Handler.content)) in records(), "completion history")
            else:
                wait(lambda: any(r[0] == "slow.txt" for r in records()), "second transfer started")
                command(panel, 245)
                wait(lambda: ("slow.txt", "canceled", 0) in records(), "cancellation history")
                assert not (files / "slow.txt").exists(), "canceled transfer published"
        # Regression: the list page must outlive its worker reply. Rejecting an
        # unaccepted offer must not erase the two already persisted rows.
        navigate(main, "file")
        panel = wait(lambda: window(247), "rejected offer panel")
        wait(lambda: user.IsWindowEnabled(user.GetDlgItem(panel, 247)), "offer ready")
        command(panel, 245)
        def retained_rows():
            count = ct.c_size_t()
            box = user.GetDlgItem(panel, 242)
            return (user.SendMessageTimeoutW(box, 0x018B, 0, None, 2, 1000,
                                            ct.byref(count)) and count.value == 2)
        wait(retained_rows, "history after rejecting an offer without reopening")
        assert user.PostMessageW(main, 0x10, 0, 0)
        assert proc.wait(timeout=15) == 0
        assert len(records()) == 2, "persistent transfer history"
        print("Verified HTTP transfer, exact bytes, no replacement, MOTW, cancellation and persistent history.")
    finally:
        server.shutdown()
        server.server_close()
        if proc.poll() is None:
            proc.kill()
            proc.wait()


if __name__ == "__main__":
    run(Path(sys.argv[1]).resolve(strict=True), Path(sys.argv[2]).resolve())
