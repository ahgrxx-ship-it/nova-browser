#!/usr/bin/env python3
"""Per-thread CPU sampler for a live process tree (Windows).

Usage:
  python thread_sampler.py --root <pid> [--interval 0.5] [--duration 60]
                           [--children] [--json out.json]

Reads kernel/user thread times (GetThreadTimes) and thread names
(GetThreadDescription) for the root process and, with --children, every
descendant NORT process. Prints the hottest threads by CPU delta.
"""
import argparse
import ctypes
import ctypes.wintypes as wt
import json
import subprocess
import sys
import time

kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
ntdll = ctypes.WinDLL("ntdll", use_last_error=True)

THREAD_QUERY_LIMITED_INFORMATION = 0x0800
PROCESS_QUERY_LIMITED_INFORMATION = 0x1000

kernel32.OpenThread.restype = wt.HANDLE
kernel32.OpenThread.argtypes = [wt.DWORD, wt.BOOL, wt.DWORD]
kernel32.CloseHandle.argtypes = [wt.HANDLE]
kernel32.GetThreadTimes.argtypes = [wt.HANDLE, ctypes.POINTER(wt.FILETIME),
                                    ctypes.POINTER(wt.FILETIME),
                                    ctypes.POINTER(wt.FILETIME),
                                    ctypes.POINTER(wt.FILETIME)]
kernel32.GetThreadTimes.restype = wt.BOOL
kernel32.GetThreadDescription.argtypes = [wt.HANDLE, ctypes.POINTER(ctypes.c_wchar_p)]
kernel32.GetThreadDescription.restype = ctypes.c_long


def ft2int(ft: wt.FILETIME) -> int:
    return (ft.dwHighDateTime << 32) | ft.dwLowDateTime


def thread_ids(pid: int):
    # Toolhelp32 snapshot
    TH32CS_SNAPTHREAD = 0x4

    class THREADENTRY32(ctypes.Structure):
        _fields_ = [("dwSize", wt.DWORD), ("cntUsage", wt.DWORD),
                    ("th32ThreadID", wt.DWORD), ("th32OwnerProcessID", wt.DWORD),
                    ("tpBasePri", wt.DWORD), ("tpDeltaPri", wt.DWORD),
                    ("dwFlags", wt.DWORD)]

    snap = kernel32.CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0)
    if snap == -1:
        return []
    out = []
    try:
        te = THREADENTRY32()
        te.dwSize = ctypes.sizeof(THREADENTRY32)
        if kernel32.Thread32First(snap, ctypes.byref(te)):
            while True:
                if te.th32OwnerProcessID == pid:
                    out.append(te.th32ThreadID)
                if not kernel32.Thread32Next(snap, ctypes.byref(te)):
                    break
    finally:
        kernel32.CloseHandle(snap)
    return out


kernel32.CreateToolhelp32Snapshot.restype = wt.HANDLE
kernel32.Thread32First.argtypes = [wt.HANDLE, ctypes.c_void_p]
kernel32.Thread32Next.argtypes = [wt.HANDLE, ctypes.c_void_p]


def sample(pid: int):
    """-> {tid: (cpu_100ns, name)}"""
    res = {}
    for tid in thread_ids(pid):
        h = kernel32.OpenThread(THREAD_QUERY_LIMITED_INFORMATION, False, tid)
        if not h:
            continue
        try:
            c, e, k, u = wt.FILETIME(), wt.FILETIME(), wt.FILETIME(), wt.FILETIME()
            if kernel32.GetThreadTimes(h, ctypes.byref(c), ctypes.byref(e),
                                       ctypes.byref(k), ctypes.byref(u)):
                cpu = ft2int(k) + ft2int(u)
                name = ""
                desc = ctypes.c_wchar_p()
                if kernel32.GetThreadDescription(h, ctypes.byref(desc)) == 0 and desc.value:
                    name = desc.value
                    ctypes.windll.kernel32.LocalFree(desc)
                res[tid] = (cpu, name)
        finally:
            kernel32.CloseHandle(h)
    return res


def descendants(root: int):
    cmd = ("Get-CimInstance Win32_Process | Select-Object ProcessId,ParentProcessId | ConvertTo-Json -Compress")
    out = subprocess.run(["powershell", "-NoProfile", "-Command", cmd],
                         capture_output=True, text=True, creationflags=0x08000000)
    data = json.loads(out.stdout or "[]")
    if isinstance(data, dict):
        data = [data]
    parent = {str(p["ProcessId"]): str(p["ParentProcessId"]) for p in data}
    tree = {root}
    changed = True
    while changed:
        changed = False
        for pid, ppid in parent.items():
            if int(ppid) in tree and int(pid) not in tree:
                tree.add(int(pid))
                changed = True
    return tree


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", type=int, required=True)
    ap.add_argument("--interval", type=float, default=0.5)
    ap.add_argument("--duration", type=float, default=60)
    ap.add_argument("--children", action="store_true")
    ap.add_argument("--json", default="")
    ap.add_argument("--top", type=int, default=25)
    args = ap.parse_args()

    pids = sorted(descendants(args.root)) if args.children else [args.root]
    prev = {pid: sample(pid) for pid in pids}
    t0 = time.time()
    totals = {}  # (pid, tid, name) -> cpu delta
    ticks = 0
    while time.time() - t0 < args.duration:
        time.sleep(args.interval)
        ticks += 1
        for pid in pids:
            cur = sample(pid)
            for tid, (cpu, name) in cur.items():
                old = prev[pid].get(tid)
                if old is None:
                    continue
                delta = cpu - old[0]
                if delta > 0:
                    key = (pid, tid, name or old[1] or f"tid{tid}")
                    totals[key] = totals.get(key, 0) + delta
            prev[pid] = cur

    elapsed = (time.time() - t0) * 10_000_000  # to 100ns
    rows = sorted(totals.items(), key=lambda kv: -kv[1])
    print(f"pids={pids} interval={args.interval}s ticks={ticks} "
          f"elapsed={elapsed/1e7:.1f}s")
    print(f"{'cpu%':>7} {'ms':>9}  pid   thread")
    for (pid, tid, name), delta in rows[:args.top]:
        pct = 100.0 * delta / elapsed
        print(f"{pct:7.2f} {delta/1e4:9.1f}  {pid:<6}{name}")

    if args.json:
        with open(args.json, "w", encoding="utf-8") as f:
            json.dump([{"pid": p, "tid": t, "name": n,
                        "cpu_ms": d / 1e4,
                        "cpu_pct": 100.0 * d / elapsed}
                       for (p, t, n), d in rows], f, indent=1)
        print("json:", args.json)
    return 0


if __name__ == "__main__":
    sys.exit(main())
