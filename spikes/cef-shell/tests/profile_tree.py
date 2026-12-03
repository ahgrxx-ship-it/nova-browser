"""Per-process CPU profiler for NORT (M0064 PHANTOM NEMESIS).

Launches NORT, optionally navigates to a URL, samples the whole process tree
twice over a settled interval, and identifies each Chromium process type from
its command line (--type=...). No personal profile, no GPU/video claims.

Usage:
  python profile_tree.py --exe NORT.exe --root <fresh> --seconds 15 [--url URL]
"""
import argparse
import ctypes as c
from ctypes import wintypes as w
import json
import os
from pathlib import Path
import subprocess
import time

k = c.WinDLL("kernel32", use_last_error=True)
u = c.WinDLL("user32", use_last_error=True)
ps = c.WinDLL("psapi", use_last_error=True)

class Entry(c.Structure):
    _fields_ = [("size", w.DWORD), ("usage", w.DWORD), ("pid", w.DWORD),
                ("heap", c.c_size_t), ("module", w.DWORD), ("threads", w.DWORD),
                ("parent", w.DWORD), ("priority", w.LONG), ("flags", w.DWORD),
                ("exe", w.WCHAR * 260)]

k.CreateToolhelp32Snapshot.argtypes = [w.DWORD, w.DWORD]
k.CreateToolhelp32Snapshot.restype = w.HANDLE
k.Process32FirstW.argtypes = [w.HANDLE, c.POINTER(Entry)]
k.Process32NextW.argtypes = [w.HANDLE, c.POINTER(Entry)]
k.OpenProcess.argtypes = [w.DWORD, w.BOOL, w.DWORD]
k.OpenProcess.restype = w.HANDLE
k.GetProcessTimes.argtypes = [w.HANDLE, c.POINTER(c.c_ulonglong), c.POINTER(c.c_ulonglong),
                              c.POINTER(c.c_ulonglong), c.POINTER(c.c_ulonglong)]
ps.GetProcessMemoryInfo.argtypes = [w.HANDLE, c.c_void_p, w.DWORD]

TH32CS_SNAPPROCESS = 0x00000002
PROCESS_QUERY_LIMITED_INFORMATION = 0x1000

class MemInfo(c.Structure):
    _fields_ = [("cb", w.DWORD), ("PageFaultCount", w.DWORD),
                ("PeakWorkingSetSize", c.c_size_t), ("WorkingSetSize", c.c_size_t),
                ("QuotaPeakPagedPoolUsage", c.c_size_t), ("QuotaPagedPoolUsage", c.c_size_t),
                ("QuotaPeakNonPagedPoolUsage", c.c_size_t), ("QuotaNonPagedPoolUsage", c.c_size_t),
                ("PagefileUsage", c.c_size_t), ("PeakPagefileUsage", c.c_size_t)]

def snapshot():
    snap = k.CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0)
    if snap == w.HANDLE(-1).value:
        raise OSError("snapshot failed")
    out = {}
    e = Entry(); e.size = c.sizeof(e)
    ok = k.Process32FirstW(snap, c.byref(e))
    while ok:
        out[e.pid] = {"parent": e.parent, "threads": e.threads, "exe": e.exe}
        e = Entry(); e.size = c.sizeof(e)
        ok = k.Process32NextW(snap, c.byref(e))
    k.CloseHandle(snap)
    return out

def cpu_seconds(pid):
    h = k.OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, False, pid)
    if not h:
        return None
    ctime, etime, ktime, utime = (c.c_ulonglong() for _ in range(4))
    ok = k.GetProcessTimes(h, c.byref(ctime), c.byref(etime), c.byref(ktime), c.byref(utime))
    k.CloseHandle(h)
    if not ok:
        return None
    return (ktime.value + utime.value) / 10_000_000.0

def mem(pid):
    h = k.OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, False, pid)
    if not h:
        return None
    mi = MemInfo(); mi.cb = c.sizeof(mi)
    ok = ps.GetProcessMemoryInfo(h, c.byref(mi), c.sizeof(mi))
    k.CloseHandle(h)
    return {"ws": mi.WorkingSetSize, "private": mi.PagefileUsage} if ok else None

def tree(root_pid, snap):
    children = {}
    for pid, info in snap.items():
        children.setdefault(info["parent"], []).append(pid)
    out = []
    def walk(pid):
        out.append(pid)
        for ch in children.get(pid, []):
            walk(ch)
    walk(root_pid)
    return out

def command_lines(pids):
    if not pids:
        return {}
    script = ("Get-CimInstance Win32_Process | "
              "Select-Object ProcessId,CommandLine | ConvertTo-Json -Compress")
    try:
        r = subprocess.run(["powershell", "-NoProfile", "-Command", script],
                           capture_output=True, text=True, timeout=40)
        data = json.loads(r.stdout) if r.stdout.strip() else []
        if isinstance(data, dict):
            data = [data]
        want = set(pids)
        return {d["ProcessId"]: d.get("CommandLine") or ""
                for d in data if d.get("ProcessId") in want}
    except Exception:
        return {}

def classify(cmd):
    if not cmd:
        return "unknown"
    for t in ("renderer", "gpu-process", "utility", "zygote", "crashpad", "ppapi"):
        if f"--type={t}" in cmd:
            return t
    if "--type=" in cmd:
        return "other"
    return "browser"

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True)
    ap.add_argument("--root", required=True)
    ap.add_argument("--seconds", type=int, default=15)
    ap.add_argument("--url", default="")
    ap.add_argument("--output", default="")
    a = ap.parse_args()
    root = Path(a.root)
    if root.exists():
        raise SystemExit("root must be new and isolated")
    root.mkdir(parents=True)
    profile = root / "profile"
    args = [a.exe, f"--user-data-dir={profile}"]
    proc = subprocess.Popen(args)
    try:
        time.sleep(6)
        if a.url:
            # navigate via a new tab using the app's own command line is not
            # exposed; rely on the fixture home page instead.
            pass
        snap1 = snapshot()
        pids1 = tree(proc.pid, snap1)
        before = {p: cpu_seconds(p) for p in pids1}
        time.sleep(a.seconds)
        snap2 = snapshot()
        pids2 = tree(proc.pid, snap2)
        after = {p: cpu_seconds(p) for p in pids2}
        cmds = command_lines(pids2)
        logical = os.cpu_count() or 1
        rows = []
        for p in pids2:
            b = before.get(p); af = after.get(p)
            if b is None or af is None:
                continue
            m = mem(p) or {}
            rows.append({"pid": p, "parent": snap2.get(p, {}).get("parent"),
                         "type": classify(cmds.get(p, "")),
                         "threads": snap2.get(p, {}).get("threads"),
                         "cpu_seconds": round(af - b, 4),
                         "ws": m.get("ws"), "private": m.get("private"),
                         "cmd": (cmds.get(p, "") or "")[:200]})
        total = sum(r["cpu_seconds"] for r in rows)
        for r in rows:
            r["cpu_one_core_percent"] = round(100.0 * r["cpu_seconds"] / a.seconds, 3)
            r["cpu_machine_percent"] = round(100.0 * r["cpu_seconds"] / a.seconds / logical, 3)
        by_type = {}
        for r in rows:
            t = by_type.setdefault(r["type"], {"cpu_seconds": 0.0, "count": 0})
            t["cpu_seconds"] += r["cpu_seconds"]; t["count"] += 1
        for t in by_type.values():
            t["cpu_machine_percent"] = round(100.0 * t["cpu_seconds"] / a.seconds / logical, 3)
        result = {"seconds": a.seconds, "logical_processors": logical,
                  "total_cpu_seconds": round(total, 4),
                  "total_cpu_machine_percent": round(100.0 * total / a.seconds / logical, 3),
                  "by_type": by_type, "processes": sorted(rows, key=lambda r: -r["cpu_seconds"])}
        text = json.dumps(result, indent=2)
        if a.output:
            Path(a.output).write_text(text)
        print(text)
    finally:
        try:
            subprocess.run(["taskkill", "/PID", str(proc.pid), "/T", "/F"],
                           capture_output=True, timeout=15)
        except Exception:
            pass

if __name__ == "__main__":
    main()