"""Read-only startup timing for an isolated NORT profile.

Measures launch -> first visible top-level window and -> enabled address bar
(readiness proxies only). No URLs, titles or page data are collected.
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import time
import benchmark_tree as counters
from ctypes import wintypes as w
import ctypes as c

u = counters.u


def first_window_ms(proc, started, deadline):
    while time.monotonic() < deadline:
        ws = counters.windows(proc.pid)
        if ws:
            return (time.perf_counter() - started) * 1000
        if proc.poll() is not None:
            raise RuntimeError("NORT exited during startup")
        time.sleep(0.02)
    return None


def run(args):
    exe = args.exe.resolve(strict=True)
    results = []
    for i in range(args.repeats):
        root = args.root.resolve() / f"run{i}"
        if root.exists():
            raise RuntimeError("Each run root must be new")
        (root / "storage" / "NORT Browser").mkdir(parents=True)
        (root / "storage" / "NORT Browser" / "profiles.ini").write_text(
            "[Language]\ndefault=en\n[Welcome]\nState=complete\n", encoding="utf-16")
        env = dict(os.environ, NORT_TEST_STORAGE_ROOT=str(root / "storage"),
                   NORT_TEST_TEMPORARY_CEF="0")
        started = time.perf_counter()
        proc = subprocess.Popen([str(exe)], cwd=exe.parent, env=env)
        try:
            win = first_window_ms(proc, started, started + 40)
            if win is None:
                raise RuntimeError("No window appeared")
            # UI-ready proxy: address control (103) present and enabled.
            ui = None
            deadline = time.perf_counter() + 10
            while time.perf_counter() < deadline:
                ws = counters.windows(proc.pid)
                if ws:
                    addr = u.GetDlgItem(ws[0], 103)
                    if addr and u.IsWindowEnabled(addr) and u.IsWindowEnabled(u.GetDlgItem(ws[0], 110)):
                        ui = (time.perf_counter() - started) * 1000
                        break
                time.sleep(0.02)
            results.append({"run": i, "window_ms": win, "ui_ready_ms": ui})
        finally:
            counters.close(proc)
    out = {"exe": str(exe), "repeats": args.repeats, "runs": results,
           "limitations": ["First window and enabled address bar are readiness proxies",
                           "OS file cache not cleared between runs",
                           "No GPU/paint/input latency attribution"]}
    with args.output.open("x", encoding="utf-8") as stream:
        json.dump(out, stream, indent=2)
    print(json.dumps({"runs": results, "output": str(args.output)}))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--exe", type=Path, required=True)
    p.add_argument("--root", type=Path, required=True)
    p.add_argument("--repeats", type=int, choices=range(1, 6), default=3)
    p.add_argument("--output", type=Path, required=True)
    run(p.parse_args())