#!/usr/bin/env python3
"""Aggregate a NORT/CEF Chrome Trace Event JSON into a CPU cost map.

Usage:
  python analyze_trace.py <trace.json> [--top 40] [--json out.json]

Reports, per process/thread/event-name: total complete-event microseconds,
count and mean, plus a per-process busy total against the trace wall time.
Sampling events (ph P/S) are aggregated separately when present.
"""
import json
import sys
import argparse
from collections import defaultdict


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("trace")
    ap.add_argument("--top", type=int, default=40)
    ap.add_argument("--json", default="")
    args = ap.parse_args()

    with open(args.trace, "r", encoding="utf-8", errors="replace") as f:
        data = json.load(f)
    events = data["traceEvents"] if isinstance(data, dict) else data

    proc_name = {}
    thread_name = {}
    agg = defaultdict(lambda: [0, 0])          # (pid,tid,name) -> [us, count]
    samples = defaultdict(int)                 # (pid,tid,name) -> count
    starts, ends = [], []
    other = defaultdict(int)

    for ev in events:
        ph = ev.get("ph")
        pid = ev.get("pid", -1)
        tid = ev.get("tid", -1)
        if ph == "M":
            name = ev.get("name")
            if name == "process_name":
                proc_name[pid] = ev.get("args", {}).get("name", "?")
            elif name == "thread_name":
                thread_name[(pid, tid)] = ev.get("args", {}).get("name", "?")
            continue
        if ph == "X":
            dur = ev.get("dur", 0)
            key = (pid, tid, ev.get("name", "?"))
            agg[key][0] += dur
            agg[key][1] += 1
            ts = ev.get("ts", 0)
            starts.append(ts)
            ends.append(ts + dur)
        elif ph in ("P", "S"):
            samples[(pid, tid, ev.get("name", "?"))] += 1
        elif ph == "E":
            ts = ev.get("ts", 0)
            starts.append(ts)
            ends.append(ts)
        elif ph == "C":
            other[ev.get("name", "?")] += 1

    if not starts:
        print("no timing events found (trace empty or categories disabled)")
        return 1

    wall_us = max(ends) - min(starts)  # ts is µs: keep µs so pct math matches

    rows = []
    for (pid, tid, name), (us, count) in agg.items():
        rows.append({
            "process": proc_name.get(pid, f"pid{pid}"),
            "pid": pid,
            "thread": thread_name.get((pid, tid), f"tid{tid}"),
            "tid": tid,
            "event": name,
            "total_us": us,
            "count": count,
            "mean_us": round(us / count, 2) if count else 0,
            "pct_wall": round(100.0 * us / wall_us, 2) if wall_us else 0,
        })
    rows.sort(key=lambda r: -r["total_us"])

    per_proc = defaultdict(int)
    for r in rows:
        per_proc[r["process"]] += r["total_us"]

    print(f"wall time: {wall_us/1_000_000:.1f} s · events timed: {sum(r['count'] for r in rows)}")
    print("\n== busy total per process (sum of complete events) ==")
    for proc, us in sorted(per_proc.items(), key=lambda kv: -kv[1]):
        print(f"  {100.0*us/wall_us:6.2f}% wall  {us/1000:9.1f} ms  {proc}")

    print(f"\n== top {args.top} (process · thread · event) ==")
    for r in rows[:args.top]:
        print(f"  {r['pct_wall']:6.2f}%  {r['total_us']/1000:9.1f} ms  "
              f"x{r['count']:<7} mean {r['mean_us']:>8.1f}us  "
              f"{r['process']} · {r['thread']} · {r['event']}")

    if samples:
        print("\n== sampling events ==")
        for (pid, tid, name), n in sorted(samples.items(), key=lambda kv: -kv[1])[:20]:
            print(f"  x{n:<8} {proc_name.get(pid, pid)} · "
                  f"{thread_name.get((pid, tid), tid)} · {name}")

    if args.json:
        with open(args.json, "w", encoding="utf-8") as f:
            json.dump({"wall_us": wall_us, "per_process": dict(per_proc),
                       "rows": rows,
                       "samples": {f"{k}": v for k, v in samples.items()}},
                      f, indent=1)
        print(f"\njson: {args.json}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
