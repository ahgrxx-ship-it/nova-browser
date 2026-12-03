"""M0071 GENESIS: measure the GUI-thread cost of link interaction in NORT.

The probe starts a fresh synthetic profile, opens the link fixture and then
drives a fixed, counted sequence of interactions through the same window
messages the user generates. While it runs it samples the whole process tree,
because a Chromium renderer is where most of the cost of a click lands.

It never contacts the network, never uses a personal profile and never changes
sandbox, TLS or isolation settings. It reports median and p90 CPU percent so a
single noisy sample cannot be presented as a result.
"""
import argparse
import ctypes as c
from ctypes import wintypes as w
import json
import os
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile
import time

k = c.WinDLL("kernel32", use_last_error=True)
u = c.WinDLL("user32", use_last_error=True)

k.CreateToolhelp32Snapshot.argtypes = [w.DWORD, w.DWORD]
k.CreateToolhelp32Snapshot.restype = w.HANDLE
k.Process32FirstW.argtypes = [w.HANDLE, c.c_void_p]
k.Process32NextW.argtypes = [w.HANDLE, c.c_void_p]
k.OpenProcess.argtypes = [w.DWORD, w.BOOL, w.DWORD]
k.OpenProcess.restype = w.HANDLE
k.CloseHandle.argtypes = [w.HANDLE]
k.GetProcessTimes.argtypes = [w.HANDLE] + [c.POINTER(w.FILETIME)] * 4
u.FindWindowW.argtypes = [w.LPCWSTR, w.LPCWSTR]
u.FindWindowW.restype = w.HWND
u.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]
u.GetWindowRect.argtypes = [w.HWND, c.POINTER(w.RECT)]
u.SetForegroundWindow.argtypes = [w.HWND]


class Entry(c.Structure):
    _fields_ = [("size", w.DWORD), ("usage", w.DWORD), ("pid", w.DWORD),
                ("heap", c.c_void_p), ("parent", w.DWORD), ("threads", w.DWORD),
                ("base_priority", w.LONG), ("flags", w.DWORD),
                ("name", w.WCHAR * 260)]


def ticks(value):
    return (value.dwHighDateTime << 32) | value.dwLowDateTime


def children_of(root):
    """Every live process whose ancestry reaches root, with its CPU seconds."""
    snapshot = k.CreateToolhelp32Snapshot(0x2, 0)
    if snapshot == w.HANDLE(-1).value:
        raise c.WinError(c.get_last_error())
    parents, names = {}, {}
    entry = Entry()
    entry.size = c.sizeof(entry)
    try:
        valid = k.Process32FirstW(snapshot, c.byref(entry))
        while valid:
            parents[entry.pid] = entry.parent
            names[entry.pid] = entry.name
            valid = k.Process32NextW(snapshot, c.byref(entry))
    finally:
        k.CloseHandle(snapshot)
    members, cpu, renderers = [], 0.0, 0
    for pid in parents:
        walk, depth = pid, 0
        while walk and walk != root and depth < 16:
            walk = parents.get(walk, 0)
            depth += 1
        if walk != root and pid != root:
            continue
        handle = k.OpenProcess(0x1000 | 0x0400, False, pid)
        if not handle:
            continue
        try:
            times = [w.FILETIME() for _ in range(4)]
            if k.GetProcessTimes(handle, *[c.byref(t) for t in times]):
                cpu += (ticks(times[2]) + ticks(times[3])) / 10_000_000
                members.append(pid)
                if "renderer" in names.get(pid, "").lower():
                    renderers += 1
        finally:
            k.CloseHandle(handle)
    return cpu, members, renderers


def wait_for_window(timeout):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        window = u.FindWindowW("NortShell", None) or u.FindWindowW("NORT", None)
        if window:
            return window
        time.sleep(0.25)
    return 0


def click_sequence(window, rounds, gap):
    """A fixed, counted interaction: move, left click, middle click, right click."""
    rect = w.RECT()
    u.GetWindowRect(window, c.byref(rect))
    width, height = rect.right - rect.left, rect.bottom - rect.top
    x0, y0 = rect.left + width // 3, rect.top + height // 2
    for index in range(rounds):
        x = x0 + (index * 7) % 220
        y = y0 + (index * 5) % 160
        lparam = ((y & 0xFFFF) << 16) | (x & 0xFFFF)
        for message in (0x0200, 0x0201, 0x0202, 0x0207, 0x0208, 0x0204, 0x0205):
            u.PostMessageW(window, message, 0, lparam)
        time.sleep(gap)


def run(args):
    profile = Path(tempfile.mkdtemp(prefix="nort-genesis-"))
    environment = dict(os.environ)
    environment["NORT_TEST_STORAGE_ROOT"] = str(profile)
    environment.setdefault("NORT_PROFILE_ROOT", str(profile))
    fixture = Path(args.fixture).resolve().as_uri()
    command = [args.exe, fixture]
    started = time.monotonic()
    process = subprocess.Popen(command, env=environment)
    try:
        window = wait_for_window(args.startup_timeout)
        if not window:
            return {"ok": False, "error": "window did not appear", "command": command}
        # Let first paint and the initial navigation settle before sampling.
        time.sleep(args.settle)
        base_cpu, members, renderers = children_of(process.pid)
        samples, last_cpu, last_time = [], base_cpu, time.monotonic()
        rounds = max(1, int(args.seconds / max(args.gap, 0.001)))
        click_sequence(window, rounds, args.gap)
        for _ in range(args.samples):
            time.sleep(args.interval)
            cpu, members, renderers = children_of(process.pid)
            now = time.monotonic()
            span = now - last_time
            if span > 0:
                samples.append(max(0.0, (cpu - last_cpu) / span * 100.0))
            last_cpu, last_time = cpu, now
        elapsed = time.monotonic() - started
    finally:
        process.terminate()
        try:
            process.wait(timeout=20)
        except subprocess.TimeoutExpired:
            process.kill()
    samples.sort()
    return {
        "ok": True,
        "fixture": fixture,
        "command": command,
        "seconds": args.seconds,
        "samples": len(samples),
        "cpu_percent_median": round(statistics.median(samples), 2) if samples else None,
        "cpu_percent_p90": round(samples[int(len(samples) * 0.9)], 2) if samples else None,
        "cpu_percent_max": round(samples[-1], 2) if samples else None,
        "renderers": renderers,
        "processes": len(members),
        "wall_seconds": round(elapsed, 1),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", required=True)
    parser.add_argument("--fixture", default="tests/fixtures/links.html")
    parser.add_argument("--seconds", type=float, default=20.0)
    parser.add_argument("--gap", type=float, default=0.05)
    parser.add_argument("--interval", type=float, default=1.0)
    parser.add_argument("--samples", type=int, default=12)
    parser.add_argument("--settle", type=float, default=6.0)
    parser.add_argument("--startup-timeout", type=float, default=60.0)
    parser.add_argument("--out", default=None)
    args = parser.parse_args()
    result = run(args)
    text = json.dumps(result, indent=2)
    print(text)
    if args.out:
        Path(args.out).parent.mkdir(parents=True, exist_ok=True)
        Path(args.out).write_text(text, encoding="utf-8")
    return 0 if result.get("ok") else 1


if __name__ == "__main__":
    sys.exit(main())
