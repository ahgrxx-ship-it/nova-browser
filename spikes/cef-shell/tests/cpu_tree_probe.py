"""Read-only, bounded Windows CPU probe for an explicitly selected NORT PID.

No URLs, command lines, page data or external process names are collected.
Endpoint cohorts can miss short-lived processes/threads; never treat this as
a complete sampled stack profile or a measurement of work completed.
"""
import argparse
import ctypes as c
from ctypes import wintypes as w
import json
from pathlib import Path
import time
import benchmark_tree as counters

k = counters.k
class ThreadEntry(c.Structure):
    _fields_ = [("size", w.DWORD), ("usage", w.DWORD), ("tid", w.DWORD),
                ("pid", w.DWORD), ("priority", w.LONG), ("delta", w.LONG),
                ("flags", w.DWORD)]

k.Thread32First.argtypes = k.Thread32Next.argtypes = [w.HANDLE, c.POINTER(ThreadEntry)]
k.OpenThread.argtypes = [w.DWORD, w.BOOL, w.DWORD]
k.OpenThread.restype = w.HANDLE
k.GetThreadTimes.argtypes = [w.HANDLE] + [c.POINTER(w.FILETIME)] * 4
k.QueryFullProcessImageNameW.argtypes = [w.HANDLE, w.DWORD, w.LPWSTR, c.POINTER(w.DWORD)]

def threads(pids):
    snapshot = k.CreateToolhelp32Snapshot(4, 0)
    if snapshot == c.c_void_p(-1).value:
        raise c.WinError(c.get_last_error())
    result = {}
    missing = 0
    entry = ThreadEntry()
    entry.size = c.sizeof(entry)
    try:
        valid = k.Thread32First(snapshot, c.byref(entry))
        while valid:
            if entry.pid in pids:
                handle = k.OpenThread(0x40, False, entry.tid)
                try:
                    times = [w.FILETIME() for _ in range(4)]
                    if handle and k.GetThreadTimes(handle, *[c.byref(t) for t in times]):
                        key = (entry.pid, entry.tid, counters.ticks(times[0]))
                        result[key] = (counters.ticks(times[2]) + counters.ticks(times[3])) / 10_000_000
                    else:
                        missing += 1
                finally:
                    if handle:
                        k.CloseHandle(handle)
            valid = k.Thread32Next(snapshot, c.byref(entry))
    finally:
        k.CloseHandle(snapshot)
    return result, missing

def run(args):
    if args.output.exists():
        raise RuntimeError("Choose a new evidence file; existing evidence is preserved")
    handle = k.OpenProcess(0x1000, False, args.pid)
    if not handle:
        raise c.WinError(c.get_last_error())
    try:
        name = c.create_unicode_buffer(32768)
        size = w.DWORD(len(name))
        if not k.QueryFullProcessImageNameW(handle, 0, name, c.byref(size)):
            raise c.WinError(c.get_last_error())
        if Path(name.value).name.lower() != "nort.exe":
            raise RuntimeError("The selected root must be NORT.exe")
        a = counters.sample(args.pid)
        ta, ma = threads({p["pid"] for p in a["processes"]})
        time.sleep(args.seconds)
        b = counters.sample(args.pid)
        tb, mb = threads({p["pid"] for p in b["processes"]})
        pa = {(p["pid"], p["created"]): p for p in a["processes"]}
        pb = {(p["pid"], p["created"]): p for p in b["processes"]}
        # Retaining the root handle also prevents PID reuse during observation.
        if not pa or not pb or not any(pid == args.pid for pid, _ in pb):
            raise RuntimeError("Selected NORT process exited during observation")
        elapsed = b["time"] - a["time"]
        cores = max(1, k.GetActiveProcessorCount(0xffff))
        def percent(seconds):
            return 100 * seconds / elapsed / cores
        processes = [{"pid": key[0], "cpu_seconds": max(0, pb[key]["cpu_seconds"] - pa[key]["cpu_seconds"])}
                     for key in pa.keys() & pb.keys()]
        for item in processes:
            item["cpu_machine_percent"] = percent(item["cpu_seconds"])
        hot = [{"pid": key[0], "tid": key[1], "cpu_seconds": max(0, tb[key] - ta[key])}
               for key in ta.keys() & tb.keys()]
        hot.sort(key=lambda item: item["cpu_seconds"], reverse=True)
        report = {"interval_seconds": elapsed, "logical_processors": cores,
                  "endpoint_cohort_stable": pa.keys() == pb.keys() and not a["missing_processes"] and not b["missing_processes"],
                  "thread_endpoint_cohort_stable": ta.keys() == tb.keys() and ma == 0 and mb == 0,
                  "cpu_machine_percent_observed": percent(sum(p["cpu_seconds"] for p in processes)),
                  "processes": sorted(processes, key=lambda p: p["cpu_seconds"], reverse=True),
                  "hottest_surviving_threads": hot[:20], "start": a, "end": b,
                  "limitations": "Endpoint sampling misses short-lived work; no stack/function, GPU, FPS or work-throughput attribution. Instrumentation adds overhead."}
        with args.output.open("x", encoding="utf-8") as output:
            json.dump(report, output, indent=2)
        print(json.dumps({key: report[key] for key in ("interval_seconds", "endpoint_cohort_stable", "cpu_machine_percent_observed")}))
    finally:
        k.CloseHandle(handle)

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pid", type=int, required=True)
    parser.add_argument("--seconds", type=int, choices=range(2, 61), default=10)
    parser.add_argument("--output", type=Path, required=True)
    run(parser.parse_args())
