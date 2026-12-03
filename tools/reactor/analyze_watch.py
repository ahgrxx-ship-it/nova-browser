#!/usr/bin/env python3
"""Aggregate a corex-profiler watch CSV for one NORT instance tree.

Usage:
  python analyze_watch.py <watch.csv> --root <pid> [--roles "pid=role;..."] [--json out.json]

Computes mean/p50/p95/max of NORT tree CPU%% of total capacity per interval,
restricted to the process tree rooted at --root, broken down by CEF role.
"""
import argparse
import collections
import csv
import json
import re
import subprocess
import sys


def load_procs():
    cmd = ("Get-CimInstance Win32_Process -Filter \"Name='NORT.exe'\" | "
           "Select-Object ProcessId,ParentProcessId,CommandLine | ConvertTo-Json -Compress")
    out = subprocess.run(["powershell", "-NoProfile", "-Command", cmd],
                         capture_output=True, text=True, creationflags=0x08000000)
    data = json.loads(out.stdout or "[]")
    if isinstance(data, dict):
        data = [data]
    return data


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("csv_path")
    ap.add_argument("--root", required=True, help="root NORT pid of the instance")
    ap.add_argument("--procs", default="", help="pid/ppid/role JSON dumped during the run")
    ap.add_argument("--name", default="NORT", help="process image name to match (NORT or chrome)")
    ap.add_argument("--json", default="")
    args = ap.parse_args()

    if args.procs:
        with open(args.procs, encoding="utf-8-sig") as f:
            raw = json.load(f)
        # accept both the CIM shape and the run-time dump shape (pid/ppid/role)
        procs = [{"ProcessId": p.get("ProcessId", p.get("pid")),
                  "ParentProcessId": p.get("ParentProcessId", p.get("ppid")),
                  "CommandLine": p.get("CommandLine", ""),
                  "role": p.get("role")}
                 for p in raw]
    else:
        procs = load_procs()
    parent = {str(p["ProcessId"]): str(p["ParentProcessId"]) for p in procs}
    role = {}
    for p in procs:
        if p.get("role"):
            role[str(p["ProcessId"])] = p["role"]
            continue
        cl = p.get("CommandLine") or ""
        m = re.search(r"--type=([a-z-]+)", cl)
        if m:
            role[str(p["ProcessId"])] = m.group(1)
        else:
            m2 = re.search(r"--utility-sub-type=([a-z_.]+)", cl)
            role[str(p["ProcessId"])] = m2.group(1) if m2 else "browser"

    root = args.root

    def in_tree(pid: str) -> bool:
        cur, seen = pid, set()
        while cur not in seen:
            seen.add(cur)
            if cur == root:
                return True
            cur = parent.get(cur)
            if cur is None:
                return False
        return False

    with open(args.csv_path, encoding="utf-8-sig", newline="") as f:
        rows = list(csv.DictReader(f))

    per = collections.defaultdict(float)
    byrole = collections.defaultdict(lambda: collections.defaultdict(float))
    pids = set()
    for r in rows:
        if args.name.upper() not in r["name"].upper():
            continue
        if not in_tree(r["pid"]):
            continue
        v = float(r["cpu_kernel_pct"] or 0) + float(r["cpu_user_pct"] or 0)
        per[r["sample_index"]] += v
        byrole[role.get(r["pid"], "?")][r["sample_index"]] += v
        pids.add(r["pid"])

    if not per:
        print("no samples for tree", root)
        return 1

    def stats(d):
        vals = [d[i] for i in sorted(d)]
        s = sorted(vals)
        return {
            "mean": round(sum(vals) / len(vals), 2),
            "p50": round(s[len(s) // 2], 2),
            "p95": round(s[max(0, int(0.95 * len(s)) - 1)], 2),
            "max": round(max(vals), 2),
            "n": len(vals),
        }

    tree = stats(per)
    print(f"tree {root} pids={sorted(pids, key=int)}")
    print(f"NORT tree: mean={tree['mean']}% p50={tree['p50']}% p95={tree['p95']}% max={tree['max']}%")
    roles = {}
    for rr, d in sorted(byrole.items()):
        st = stats(d)
        roles[rr] = st
        print(f"  {rr:18s}: mean={st['mean']}% p95={st['p95']}% max={st['max']}%")

    if args.json:
        with open(args.json, "w", encoding="utf-8") as f:
            json.dump({"tree": tree, "roles": roles, "pids": sorted(pids, key=int),
                       "roles_map": {p: role.get(p, "?") for p in sorted(pids, key=int)}},
                      f, indent=1)
        print("json:", args.json)
    return 0


if __name__ == "__main__":
    sys.exit(main())
