"""Bounded active-playback CPU probe for NORT (M0065 Titan).

Serves a local autoplay/loop muted page that plays a real 1080p H.264 clip,
launches the central NORT build against it with an isolated profile, samples the
whole process tree, then closes only the processes it launched.

Read-only evidence. No user data. Not a substitute for a controlled benchmark.
"""
import argparse
import functools
import http.server
import json
import os
import subprocess
import threading
import time
from pathlib import Path

import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "spikes" / "cef-shell" / "tests"))
import cpu_tree_probe as probe  # noqa: E402

PAGE = """<!doctype html><meta charset=utf-8><title>NORT Titan Probe</title>
<style>html,body{margin:0;height:100%;background:#000}video{width:100%;height:100%}</style>
<video id=v autoplay muted loop playsinline preload=auto
 src="__SRC__"></video>
<script>v.muted=true;v.play().catch(()=>{});</script>"""


def serve(directory):
    handler = functools.partial(http.server.SimpleHTTPRequestHandler, directory=str(directory))
    httpd = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    return httpd, httpd.server_address[1]


def activate(pid):
    """Bring the process's top-level window to the foreground so Chromium does
    not mark it occluded and throttle rendering/decoding."""
    import ctypes
    from ctypes import wintypes
    user32 = ctypes.windll.user32
    found = []

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def cb(hwnd, _):
        wpid = wintypes.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(wpid))
        if wpid.value == pid and user32.IsWindowVisible(hwnd):
            found.append(hwnd)
        return True

    user32.EnumWindows(cb, 0)
    for hwnd in found:
        user32.ShowWindow(hwnd, 3)  # SW_MAXIMIZE
        user32.SetForegroundWindow(hwnd)


def close_tree(pid):
    subprocess.run(["taskkill", "/PID", str(pid), "/T", "/F"],
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def run(args):
    if args.output.exists():
        raise RuntimeError("Choose a new evidence file; existing evidence is preserved")
    page_dir = Path(args.root)
    page_dir.mkdir(parents=True, exist_ok=True)
    (page_dir / "index.html").write_text(PAGE.replace("__SRC__", args.src), encoding="utf-8")
    httpd, port = serve(page_dir)
    env = dict(os.environ, NORT_TEST_STORAGE_ROOT=str(Path(args.root) / "storage"),
               NORT_TEST_TEMPORARY_CEF="0")
    proc = subprocess.Popen([str(Path(args.exe))], cwd=str(Path(args.exe).parent), env=env)
    try:
        time.sleep(args.warmup)
        activate(proc.pid)
        time.sleep(3)
        handle = probe.k.OpenProcess(0x1000, False, proc.pid)
        if not handle:
            raise RuntimeError("NORT root not found")
        probe.k.CloseHandle(handle)
        probe.run(argparse.Namespace(pid=proc.pid, seconds=args.seconds, output=args.output))
        print(json.dumps({"root_pid": proc.pid, "port": port, "src": args.src,
                          "evidence": str(args.output)}))
    finally:
        close_tree(proc.pid)
        httpd.shutdown()


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--exe", type=Path, required=True)
    p.add_argument("--root", type=Path, required=True)
    p.add_argument("--src", required=True)
    p.add_argument("--warmup", type=int, default=16)
    p.add_argument("--seconds", type=int, default=15)
    p.add_argument("--output", type=Path, required=True)
    run(p.parse_args())