"""Sentinel orchestrator. Runs every P0/P1/P2 suite in sequence against a
fresh synthetic root and writes one combined JSON verdict.

Usage:
  python run_all.py --exe <path\\NORT.exe> --out <report_dir>
Only one browser instance runs at a time (single-mission, low-memory hosts).
"""
import argparse
import importlib
import json
import sys
import time
from pathlib import Path

SUITES = [
    ("p0-lifecycle", "test_p0_lifecycle"),
    ("p1-window", "test_p1_window"),
]

def run(args):
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    results = {}
    for i, (name, mod_name) in enumerate(SUITES):
        mod = importlib.import_module(mod_name)
        root = out / ("root-%s" % name)
        argv_backup = sys.argv[:]
        sys.argv = [mod_name, "--exe", args.exe, "--root", str(root),
                    "--out", str(out)]
        code = 1
        try:
            code = mod.run(argparse.Namespace(
                exe=args.exe, root=str(root), out=str(out), settle="5"))
        except Exception as exc:  # collect, continue with next suite
            (out / ("%s.error.txt" % name)).write_text(
                "%s: %s\n" % (type(exc).__name__, exc), encoding="utf-8")
            results[name] = {"status": "error", "error": str(exc)}
            continue
        finally:
            sys.argv = argv_backup
        results[name] = {"status": "pass" if code == 0 else "fail"}
    combined = out / "sentinel_summary.json"
    combined.write_text(json.dumps({
        "run": time.strftime("%Y-%m-%dT%H:%M:%S"),
        "exe": args.exe, "suites": results,
        "failed": [k for k, v in results.items() if v["status"] != "pass"],
    }, indent=2), encoding="utf-8")
    print("Combined:", combined)
    return 0 if all(v["status"] == "pass" for v in results.values()) else 1

if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True)
    ap.add_argument("--out", required=True)
    sys.exit(run(ap.parse_args()))
