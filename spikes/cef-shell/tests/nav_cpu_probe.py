"""Read-only navigation CPU characterization for an owned synthetic fixture.

Launches NORT against an isolated prepared profile, drives equivalent synthetic
page loads through the existing benchmark fixture server, and samples whole-tree
per-process CPU before/at/after navigation. No URLs, titles or page data leave
the process; only aggregate CPU and counts are reported.
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import threading
import time
import benchmark_tree as tree
from benchmark_tree import Page, windows, title, close
from http.server import ThreadingHTTPServer
import ctypes as c
from ctypes import wintypes as w

u = tree.u
u.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]
u.GetDlgItem.argtypes = [w.HWND, c.c_int]
u.GetDlgItem.restype = w.HWND


def cpu_delta(a, b):
    pa = {(p["pid"], p["created"]): p for p in a["processes"]}
    pb = {(p["pid"], p["created"]): p for p in b["processes"]}
    common = pa.keys() & pb.keys()
    delta = sum(max(0, pb[k]["cpu_seconds"] - pa[k]["cpu_seconds"]) for k in common)
    elapsed = b["time"] - a["time"]
    cores = max(1, tree.k.GetActiveProcessorCount(0xffff))
    per = sorted(
        [{"pid": k[0], "cpu_seconds": max(0, pb[k]["cpu_seconds"] - pa[k]["cpu_seconds"])}
         for k in common], key=lambda p: p["cpu_seconds"], reverse=True)
    return {"one_core_percent": 100 * delta / elapsed,
            "machine_percent": 100 * delta / elapsed / cores,
            "stable": pa.keys() == pb.keys() and not a["missing_processes"] and not b["missing_processes"],
            "per_process": per, "elapsed": elapsed}


def run(args):
    exe = args.exe.resolve(strict=True)
    root = args.root.resolve()
    if root.exists():
        raise RuntimeError("Root must be new")
    (root / "storage" / "NORT Browser").mkdir(parents=True)
    (root / "storage" / "NORT Browser" / "profiles.ini").write_text(
        "[Language]\ndefault=en\n[Welcome]\nState=complete\n", encoding="utf-16")
    env = dict(os.environ, NORT_TEST_STORAGE_ROOT=str(root / "storage"),
               NORT_TEST_TEMPORARY_CEF="0")
    # Untimed first launch creates the SQLite schema before seeding a session.
    bootstrap = subprocess.Popen([str(exe)], cwd=exe.parent, env=env)
    bdeadline = time.monotonic() + 35
    while time.monotonic() < bdeadline:
        ws = windows(bootstrap.pid)
        if ws:
            break
        if bootstrap.poll() is not None:
            raise RuntimeError("Bootstrap failed")
        time.sleep(0.05)
    else:
        raise RuntimeError("Bootstrap window timeout")
    time.sleep(2)
    close(bootstrap)
    server = ThreadingHTTPServer(("127.0.0.1", 0), Page)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    urls = [f"http://127.0.0.1:{server.server_port}/{i}" for i in range(args.tabs)]
    import sqlite3
    with sqlite3.connect(root / "storage" / "NORT Browser" / "browser.sqlite3") as db:
        if db.execute("PRAGMA user_version").fetchone()[0] >= 5:
            options = json.dumps({"mode": 0, "excluded": []})
            db.execute("INSERT INTO feather_options VALUES(1,?) ON CONFLICT(id) DO UPDATE SET payload=excluded.payload", (options,))
        payload = json.dumps({"urls": urls, "active": args.tabs // 2,
                              "titles": [f"Feather fixture {i}" for i in range(args.tabs)]})
        db.execute("INSERT INTO session_snapshots VALUES('current',?) ON CONFLICT(slot) DO UPDATE SET payload=excluded.payload", (payload,))
    proc = subprocess.Popen([str(exe)], cwd=exe.parent, env=env)
    report = {"tabs": args.tabs, "urls_requested": 0}
    try:
        deadline = time.monotonic() + 40
        while time.monotonic() < deadline:
            ws = windows(proc.pid)
            if ws and "Feather fixture" in title(ws[0]):
                break
            if proc.poll() is not None:
                raise RuntimeError("NORT exited during startup")
            time.sleep(0.05)
        else:
            raise RuntimeError("Fixture did not become usable")
        time.sleep(3)
        idle_a = tree.sample(proc.pid)
        time.sleep(args.idle)
        idle_b = tree.sample(proc.pid)
        report["idle"] = cpu_delta(idle_a, idle_b)
        # Drive navigation across all fixtures and sample during the burst.
        Page.hits.clear(); Page.counts.clear()
        nav_a = tree.sample(proc.pid)
        start = time.perf_counter()
        hwnd = windows(proc.pid)[0]
        for step in range(args.tabs):
            selected = (args.tabs // 2 + step + 1) % args.tabs
            u.PostMessageW(hwnd, 0x8001, 2, 0)
            until = time.monotonic() + 20
            while time.monotonic() < until and title(hwnd) != f"NORT Browser | Feather fixture {selected}":
                time.sleep(0.02)
        nav_b = tree.sample(proc.pid)
        report["navigation_burst"] = cpu_delta(nav_a, nav_b)
        report["navigation_burst"]["wall_ms"] = (time.perf_counter() - start) * 1000
        report["navigation_burst"]["pages_loaded"] = len(Page.hits)
        time.sleep(4)
        post_a = tree.sample(proc.pid)
        time.sleep(args.idle)
        post_b = tree.sample(proc.pid)
        report["post_navigation_idle"] = cpu_delta(post_a, post_b)
        with args.output.open("x", encoding="utf-8") as stream:
            json.dump(report, stream, indent=2)
        print(json.dumps({
            "idle_machine": report["idle"]["machine_percent"],
            "nav_one_core": report["navigation_burst"]["one_core_percent"],
            "nav_machine": report["navigation_burst"]["machine_percent"],
            "nav_wall_ms": report["navigation_burst"]["wall_ms"],
            "pages_loaded": report["navigation_burst"]["pages_loaded"],
            "post_idle_machine": report["post_navigation_idle"]["machine_percent"],
            "output": str(args.output)}))
    finally:
        try:
            if proc.poll() is None:
                close(proc)
        finally:
            server.shutdown(); server.server_close()


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--exe", type=Path, required=True)
    p.add_argument("--root", type=Path, required=True)
    p.add_argument("--tabs", type=int, choices=(5, 10), default=5)
    p.add_argument("--idle", type=int, choices=range(2, 31), default=5)
    p.add_argument("--output", type=Path, required=True)
    run(p.parse_args())