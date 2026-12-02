"""Read-only minimized CPU measurement for an isolated prepared NORT profile.

Minimizes the owned top-level window, settles, then samples whole-tree CPU.
No URLs, titles or page data are collected.
"""
import argparse
import ctypes as c
from ctypes import wintypes as w
import json
import os
from pathlib import Path
import subprocess
import time
import benchmark_tree as counters

u = counters.u
u.ShowWindow.argtypes = [w.HWND, c.c_int]
u.IsIconic.argtypes = [w.HWND]


def run(args):
    root = args.profile.resolve()
    exe = args.exe.resolve(strict=True)
    if not (root / "browser.sqlite3").exists():
        raise RuntimeError("Profile must already be prepared")
    if args.output.exists():
        raise RuntimeError("Choose a new output file")
    env = dict(os.environ, NORT_TEST_STORAGE_ROOT=str(root.parent),
               NORT_TEST_TEMPORARY_CEF="0")
    proc = subprocess.Popen([str(exe)], cwd=exe.parent, env=env)
    report = {"profile": str(root)}
    try:
        deadline = time.monotonic() + 40
        hwnd = None
        while time.monotonic() < deadline:
            ws = counters.windows(proc.pid)
            if ws:
                hwnd = ws[0]
                break
            if proc.poll() is not None:
                raise RuntimeError("NORT exited during startup")
            time.sleep(0.05)
        if hwnd is None:
            raise RuntimeError("No window appeared")
        u.ShowWindow(hwnd, 6)  # SW_MINIMIZE
        time.sleep(1)
        report["is_iconic"] = bool(u.IsIconic(hwnd))
        time.sleep(args.settle)
        a = counters.sample(proc.pid)
        time.sleep(args.seconds)
        b = counters.sample(proc.pid)
        pa = {(p["pid"], p["created"]): p for p in a["processes"]}
        pb = {(p["pid"], p["created"]): p for p in b["processes"]}
        common = pa.keys() & pb.keys()
        delta = sum(max(0, pb[k]["cpu_seconds"] - pa[k]["cpu_seconds"]) for k in common)
        elapsed = b["time"] - a["time"]
        cores = max(1, counters.k.GetActiveProcessorCount(0xffff))
        report["minimized"] = {
            "duration_seconds": elapsed, "logical_processors": cores,
            "stable_endpoint_cohort": pa.keys() == pb.keys()
            and not a["missing_processes"] and not b["missing_processes"],
            "cpu_one_core_percent": 100 * delta / elapsed,
            "cpu_machine_percent": 100 * delta / elapsed / cores,
            "private_commit_bytes_end": b["private_commit_bytes"],
            "working_set_sum_bytes_end": b["working_set_sum_bytes"],
            "per_process": sorted(
                [{"pid": k[0], "cpu_seconds": max(0, pb[k]["cpu_seconds"] - pa[k]["cpu_seconds"])}
                 for k in common], key=lambda p: p["cpu_seconds"], reverse=True),
            "limitations": ["Endpoint sampling can miss short-lived processes",
                            "Working sets sum shared pages", "No GPU attribution"],
        }
        with args.output.open("x", encoding="utf-8") as stream:
            json.dump(report, stream, indent=2)
        print(json.dumps({"is_iconic": report["is_iconic"],
                          "min_cpu_machine_percent": report["minimized"]["cpu_machine_percent"],
                          "stable": report["minimized"]["stable_endpoint_cohort"],
                          "output": str(args.output)}))
    finally:
        counters.close(proc)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--exe", type=Path, required=True)
    p.add_argument("--profile", type=Path, required=True)
    p.add_argument("--seconds", type=int, choices=range(2, 121), default=12)
    p.add_argument("--settle", type=int, choices=range(1, 61), default=8)
    p.add_argument("--output", type=Path, required=True)
    run(p.parse_args())