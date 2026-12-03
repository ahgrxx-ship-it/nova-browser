"""Read-only, bounded Windows CPU probe for an explicitly selected NORT PID.

Retained process handles preserve identity and final CPU after observed children
exit. Processes born AND exited between discovery polls can still be missed.
No URLs, command lines, page data or external process names are collected.
This is not a stack profiler or evidence of equivalent work/FPS/video playback.
"""
import argparse
import ctypes as c
from ctypes import wintypes as w
import json
from pathlib import Path
import time
import benchmark_tree as counters
from cpu_tree_accounting import (CpuAccounting, child_within_parent_lifetime,
                                 summarize_intervals)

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
    result, missing = {}, 0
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


def process_times(handle):
    times = [w.FILETIME() for _ in range(4)]
    if not k.GetProcessTimes(handle, *[c.byref(t) for t in times]):
        raise c.WinError(c.get_last_error())
    return (counters.ticks(times[0]), counters.ticks(times[1]),
            (counters.ticks(times[2]) + counters.ticks(times[3])) / 10_000_000)


def process_entries():
    snapshot = k.CreateToolhelp32Snapshot(2, 0)
    if snapshot == c.c_void_p(-1).value:
        raise c.WinError(c.get_last_error())
    entry = counters.Entry()
    entry.size = c.sizeof(entry)
    result = []
    try:
        valid = k.Process32FirstW(snapshot, c.byref(entry))
        while valid:
            result.append((entry.pid, entry.parent))
            valid = k.Process32NextW(snapshot, c.byref(entry))
    finally:
        k.CloseHandle(snapshot)
    return result


class ProcessTree:
    """Bounded retained query handles; closing this object never stops a process."""

    def __init__(self, pid, max_processes=1024):
        self.pid, self.max_processes = pid, max_processes
        self.items = {}
        self.accounting = CpuAccounting()
        self.failed_reads = self.failed_discoveries = self.memory_reads_missing = 0
        self.cap_reached = False
        self.late_preexisting_discoveries = 0
        self.start_wall_ticks = None

    def close(self):
        for item in self.items.values():
            k.CloseHandle(item["handle"])
        self.items.clear()

    def add(self, pid, parent=None, initial=False):
        if pid in self.items:
            return False
        if len(self.items) >= self.max_processes:
            self.cap_reached = True
            return False
        handle = k.OpenProcess(0x1410, False, pid)
        if not handle:
            handle = k.OpenProcess(0x1000, False, pid)
        if not handle:
            self.failed_discoveries += 1
            return False
        try:
            created, exited, cpu = process_times(handle)
            if parent is not None:
                parent_created, parent_exited, _ = process_times(parent["handle"])
                if parent_created != parent["created"] or not child_within_parent_lifetime(
                        created, parent_created, parent_exited):
                    return False
                parent["exited"] = parent_exited
            include_lifetime = (not initial and self.start_wall_ticks is not None
                                and created >= self.start_wall_ticks)
            if not initial and not include_lifetime:
                self.late_preexisting_discoveries += 1
            self.accounting.observe((pid, created), cpu, include_lifetime=include_lifetime)
            self.items[pid] = {"handle": handle, "created": created,
                               "exited": exited, "parent": parent["pid"] if parent else None,
                               "pid": pid}
            handle = None
            return True
        except OSError:
            self.failed_discoveries += 1
            return False
        finally:
            if handle:
                k.CloseHandle(handle)

    def sample(self, initial=False):
        # Refresh lifetimes before descendant discovery. Retaining handles avoids
        # PID reuse while measuring; lifetime checks reject unrelated descendants.
        for pid, item in self.items.items():
            try:
                created, exited, cpu = process_times(item["handle"])
                if created != item["created"]:
                    raise RuntimeError("Retained process identity changed")
                item["exited"] = exited
                self.accounting.observe((pid, created), cpu)
            except OSError:
                self.failed_reads += 1
        entries = process_entries()
        while True:
            discovered = False
            for pid, parent_pid in entries:
                if pid in self.items or parent_pid not in self.items:
                    continue
                if self.add(pid, self.items[parent_pid], initial):
                    discovered = True
            if not discovered:
                break
        private, working, active, missing = 0, 0, [], 0
        for pid, item in self.items.items():
            if item["exited"]:
                continue
            memory = counters.Memory()
            memory.cb = c.sizeof(memory)
            if counters.ps.GetProcessMemoryInfo(item["handle"], c.byref(memory), memory.cb):
                private += memory.private
                working += memory.ws
            else:
                missing += 1
            active.append(pid)
        self.memory_reads_missing += missing
        return {"private_commit_bytes": private, "working_set_sum_bytes": working,
                "active_pids": active, "missing_memory_reads": missing,
                "cpu_seconds_observed": self.accounting.total_seconds}


def run(args):
    if args.output.exists():
        raise RuntimeError("Choose a new evidence file; existing evidence is preserved")
    # Keep the existing programmatic callers (pid/seconds/output) compatible.
    interval = getattr(args, "interval", 1.0)
    tree = ProcessTree(args.pid, getattr(args, "max_processes", 1024))
    try:
        if not tree.add(args.pid, initial=True):
            raise RuntimeError("Cannot query selected root")
        name, size = c.create_unicode_buffer(32768), w.DWORD(32768)
        if not k.QueryFullProcessImageNameW(tree.items[args.pid]["handle"], 0, name, c.byref(size)):
            raise c.WinError(c.get_last_error())
        if Path(name.value).name.lower() != "nort.exe":
            raise RuntimeError("The selected root must be NORT.exe")
        start = tree.sample(initial=True)
        if tree.items[args.pid]["exited"]:
            raise RuntimeError("Selected NORT process has already exited")
        ta, ma = threads(set(start["active_pids"]))
        # Exclude setup/discovery/thread-enumeration CPU from both the total and
        # per-process report. Otherwise process totals would include setup while
        # the sampled interval deltas did not.
        tree.accounting = CpuAccounting()
        for pid, item in tree.items.items():
            created, exited, cpu = process_times(item["handle"])
            item["exited"] = exited
            tree.accounting.observe((pid, created), cpu)
        tree.start_wall_ticks = time.time_ns() // 100 + 116444736000000000
        began = previous_time = time.perf_counter()
        previous_cpu = tree.accounting.total_seconds
        samples, intervals = [], []
        deadline = began + args.seconds
        while previous_time < deadline:
            time.sleep(min(interval, max(0, deadline - previous_time)))
            sample = tree.sample()
            last_active_pids = sample.pop("active_pids")
            now, total_cpu = time.perf_counter(), tree.accounting.total_seconds
            intervals.append({"seconds": now - previous_time,
                              "cpu_seconds": total_cpu - previous_cpu})
            sample["elapsed_seconds"] = now - began
            samples.append(sample)
            previous_time, previous_cpu = now, total_cpu
        tb, mb = threads(set(last_active_pids))
        elapsed = previous_time - began
        cores = max(1, k.GetActiveProcessorCount(0xffff))
        summary = summarize_intervals(intervals, cores)
        processes = [{"pid": identity[0], "created": identity[1],
                      "cpu_seconds": record["cpu_seconds"],
                      "cpu_machine_percent": 100 * record["cpu_seconds"] / elapsed / cores,
                      "exited_during_probe": bool(tree.items[identity[0]]["exited"])}
                     for identity, record in tree.accounting.records.items()]
        hot = [{"pid": key[0], "tid": key[1], "cpu_seconds": max(0, tb[key] - ta[key])}
               for key in ta.keys() & tb.keys()]
        hot.sort(key=lambda item: item["cpu_seconds"], reverse=True)
        report = {"interval_seconds": elapsed, "requested_sample_seconds": interval,
                  "logical_processors": cores, **summary,
                  "cpu_machine_percent_observed": summary["cpu_machine_percent_mean"],
                  "root_exited": bool(tree.items[args.pid]["exited"]),
                  "failed_process_reads": tree.failed_reads,
                  "failed_child_discoveries": tree.failed_discoveries,
                  "missing_memory_reads": tree.memory_reads_missing,
                  "process_limit_reached": tree.cap_reached,
                  "counter_regressions": tree.accounting.counter_regressions,
                  "late_preexisting_discoveries": tree.late_preexisting_discoveries,
                  "thread_endpoint_cohort_stable": ta.keys() == tb.keys() and ma == mb == 0,
                  "processes": sorted(processes, key=lambda p: p["cpu_seconds"], reverse=True),
                  "hottest_surviving_threads": hot[:20], "start": start,
                  "samples": samples, "intervals": intervals,
                  "limitations": "Polling can miss processes born and exited between discovery polls, "
                  "or descendants of never-observed parents. Access failures/caps undercount. "
                  "Late-discovered preexisting process CPU starts at discovery, not retroactively. "
                  "Retained handles include final CPU of observed exited children. Thread results "
                  "only cover endpoint survivors; no stack/function, GPU, FPS or throughput attribution. "
                  "Percentiles describe sampling intervals, not instantaneous peaks. Instrumentation "
                  "adds overhead. Working sets can double-count shared pages."}
        with args.output.open("x", encoding="utf-8") as output:
            json.dump(report, output, indent=2)
        print(json.dumps({key: report[key] for key in (
            "interval_seconds", "cpu_machine_percent_mean", "cpu_machine_percent_p95_interval",
            "cpu_machine_percent_p99_interval", "failed_process_reads", "process_limit_reached")}))
    finally:
        tree.close()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pid", type=int, required=True)
    parser.add_argument("--seconds", type=int, metavar="2..3600", default=30)
    parser.add_argument("--interval", type=float, default=1.0)
    parser.add_argument("--max-processes", type=int, default=1024)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if not 2 <= args.seconds <= 3600 or not .25 <= args.interval <= 5 or not 1 <= args.max_processes <= 4096:
        parser.error("seconds must be 2..3600, interval 0.25..5 and max-processes 1..4096")
    run(args)
