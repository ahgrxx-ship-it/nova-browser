"""Read-only idle CPU/RAM measurement for an isolated, already-prepared NORT profile.

Reuses benchmark_tree counters (process-tree private commit, working set, CPU).
No URLs, titles or page data are collected. Endpoint cohorts can miss short-lived
processes; this is not a sampled stack/function profile.
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import time
import benchmark_tree as counters


def run(args):
    root = args.profile.resolve()
    exe = args.exe.resolve(strict=True)
    if not (root / "browser.sqlite3").exists():
        raise RuntimeError("Profile must already be prepared (browser.sqlite3 present)")
    out = args.output
    if out.exists():
        raise RuntimeError("Choose a new output file; existing evidence is preserved")
    env = dict(os.environ, NORT_TEST_STORAGE_ROOT=str(root.parent),
               NORT_TEST_TEMPORARY_CEF="0")
    proc = subprocess.Popen([str(exe)], cwd=exe.parent, env=env)
    report = {"profile": str(root), "exe": str(exe)}
    try:
        # Wait for the main visible window to appear (readiness proxy only).
        deadline = time.monotonic() + 40
        first_window = None
        while time.monotonic() < deadline:
            ws = counters.windows(proc.pid)
            if ws:
                first_window = time.perf_counter()
                break
            if proc.poll() is not None:
                raise RuntimeError("NORT exited during startup")
            time.sleep(0.05)
        if first_window is None:
            raise RuntimeError("No visible window appeared")
        report["window_ms"] = (first_window - report.get("_t0", first_window)) * 1000
        # Settle, then sample two endpoints around the idle interval.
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
        after_ids = set(pb)
        before_ids = set(pa)
        report["idle"] = {
            "duration_seconds": elapsed,
            "logical_processors": cores,
            "stable_endpoint_cohort": before_ids == after_ids
            and not a["missing_processes"] and not b["missing_processes"],
            "new_processes_at_endpoint": len(after_ids - before_ids),
            "exited_processes_at_endpoint": len(before_ids - after_ids),
            "cpu_one_core_percent": 100 * delta / elapsed,
            "cpu_machine_percent": 100 * delta / elapsed / cores,
            "private_commit_bytes_end": b["private_commit_bytes"],
            "working_set_sum_bytes_end": b["working_set_sum_bytes"],
            "process_count_end": len(b["processes"]),
            "processes": sorted(
                [{"pid": k[0], "cpu_seconds": max(0, pb[k]["cpu_seconds"] - pa[k]["cpu_seconds"]),
                  "private_bytes": pb[k]["private_bytes"], "working_set_bytes": pb[k]["working_set_bytes"]}
                 for k in common],
                key=lambda p: p["cpu_seconds"], reverse=True),
            "limitations": ["Working sets sum shared pages; not unique RAM",
                            "Private commit is PrivateUsage",
                            "Endpoint sampling can miss short-lived processes",
                            "No GPU, function or work-throughput attribution"],
        }
        report.pop("_t0", None)
        with out.open("x", encoding="utf-8") as stream:
            json.dump(report, stream, indent=2)
        print(json.dumps({"window_ms": report["window_ms"],
                          "idle_cpu_machine_percent": report["idle"]["cpu_machine_percent"],
                          "private_commit_bytes_end": report["idle"]["private_commit_bytes_end"],
                          "working_set_sum_bytes_end": report["idle"]["working_set_sum_bytes_end"],
                          "stable": report["idle"]["stable_endpoint_cohort"],
                          "output": str(out)}))
    finally:
        counters.close(proc)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--exe", type=Path, required=True)
    p.add_argument("--profile", type=Path, required=True, help="Prepared 'NORT Browser' profile dir")
    p.add_argument("--seconds", type=int, choices=range(2, 121), default=10)
    p.add_argument("--settle", type=int, choices=range(1, 61), default=6)
    p.add_argument("--output", type=Path, required=True)
    run(p.parse_args())