"""Equivalent active-load comparison: NORT vs Chrome (M0080 Overclock).

Launches the given browser (NORT or Chrome) with an isolated profile at the SAME
local active page (rAF + scroll + input) and samples the whole process tree with
the canonical ProcessTree/counters from cpu_tree_probe (no second meter). Reports
mean/median/p95/p99 machine % and per-process CPU. Closes only what it launched.

Not a stack profiler; no FPS/throughput attribution. Evidence only.
"""
import argparse
import json
import os
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "spikes" / "cef-shell" / "tests"))
import active_page_probe as app  # noqa: E402
import cpu_tree_probe as probe  # noqa: E402
import benchmark_tree as counters  # noqa: E402
from cpu_tree_accounting import CpuAccounting, summarize_intervals  # noqa: E402

k = counters.k


def sample_tree(pid, seconds, interval, output):
    tree = probe.ProcessTree(pid)
    if not tree.add(pid, initial=True):
        raise RuntimeError("Cannot query root")
    start = tree.sample(initial=True)
    tree.accounting = CpuAccounting()
    for pid2, item in tree.items.items():
        created, exited, cpu = probe.process_times(item["handle"])
        item["exited"] = exited
        tree.accounting.observe((pid2, created), cpu)
    began = previous_time = time.perf_counter()
    previous_cpu = tree.accounting.total_seconds
    intervals, samples = [], []
    deadline = began + seconds
    while previous_time < deadline:
        time.sleep(min(interval, max(0, deadline - previous_time)))
        sample = tree.sample()
        sample.pop("active_pids", None)
        now, total_cpu = time.perf_counter(), tree.accounting.total_seconds
        intervals.append({"seconds": now - previous_time, "cpu_seconds": total_cpu - previous_cpu})
        samples.append(sample)
        previous_time, previous_cpu = now, total_cpu
    elapsed = previous_time - began
    cores = max(1, k.GetActiveProcessorCount(0xffff))
    summary = summarize_intervals(intervals, cores)
    processes = [{"pid": i[0], "cpu_seconds": r["cpu_seconds"],
                  "cpu_machine_percent": 100 * r["cpu_seconds"] / elapsed / cores}
                 for i, r in tree.accounting.records.items()]
    processes.sort(key=lambda p: p["cpu_seconds"], reverse=True)
    report = {"logical_processors": cores, **summary, "processes": processes}
    Path(output).write_text(json.dumps(report, indent=2), encoding="utf-8")
    tree.close()
    return report


def run(args):
    httpd, port = app.serve()
    url = f"http://127.0.0.1:{port}/"
    profile = Path(args.root) / "profile"
    env = dict(os.environ)
    if args.kind == "nort":
        env.update(NORT_TEST_STORAGE_ROOT=str(Path(args.root) / "storage"), NORT_TEST_TEMPORARY_CEF="0")
        cmd = [str(Path(args.exe)), url]
    else:
        cmd = [str(Path(args.exe)), f"--user-data-dir={profile}", "--no-first-run",
               "--no-default-browser-check", "--disable-features=Translate", url]
    proc = subprocess.Popen(cmd, cwd=str(Path(args.exe).parent), env=env)
    try:
        time.sleep(args.warmup)
        rep = sample_tree(proc.pid, args.seconds, args.interval, args.output)
        print(json.dumps({"kind": args.kind, "url": url, "pid": proc.pid,
                          "mean": rep["cpu_machine_percent_mean"],
                          "p95": rep["cpu_machine_percent_p95_interval"],
                          "p99": rep["cpu_machine_percent_p99_interval"]}))
    finally:
        print(json.dumps({"close": app.close_bounded(proc.pid)}))
        httpd.shutdown()


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--exe", type=Path, required=True)
    p.add_argument("--kind", choices=["nort", "chrome"], required=True)
    p.add_argument("--root", type=Path, required=True)
    p.add_argument("--warmup", type=int, default=12)
    p.add_argument("--seconds", type=int, default=20)
    p.add_argument("--interval", type=float, default=1.0)
    p.add_argument("--output", type=Path, required=True)
    run(p.parse_args())