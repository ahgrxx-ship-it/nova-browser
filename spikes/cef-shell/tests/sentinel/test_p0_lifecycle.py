"""P0 — arranque, navegación sintética, cierre limpio y procesos residuales.

Usage:
  python test_p0_lifecycle.py --exe <path\\NORT.exe> --out <report_dir>

Rules: synthetic profile only (NORT_TEST_STORAGE_ROOT under a fresh root),
fresh and isolated directory per run, no personal data.
"""
import argparse
import sys
import time
from pathlib import Path

import sentinel_lib as s

BOOT_TIMEOUT = 35

def run(args):
    exe = Path(args.exe).resolve(strict=True)
    root = Path(args.root).resolve()
    if root.exists():
        raise RuntimeError("Root must be new and isolated: " + str(root))
    root.mkdir(parents=True)
    report = s.Report("sentinel-p0-lifecycle", Path(args.out))
    report.env_info(exe, "nort")
    profile = s.fixture_profile(root)
    env = {"NORT_TEST_STORAGE_ROOT": str(root / "storage"),
           "NORT_TEST_TEMPORARY_CEF": "0"}

    # --- Case 1: boot ---------------------------------------------------
    proc = None
    try:
        proc = s.launch(exe, env_extra=env)
        home = None
        try:
            def home_ready():
                for hwnd in s.windows_of(proc.pid, nort_only=True):
                    if "NORT Home" in s.title(hwnd):
                        return hwnd
                return False
            s.wait(lambda: bool(home_ready()), BOOT_TIMEOUT, 0.05, "NORT Home window")
            home = home_ready()
            report.case("boot.window_home", "pass",
                        "Window class NortCefPrototype titled NORT Home appeared",
                        evidence=[s.screenshot(home, Path(args.out) / "boot_home.png")])
        except TimeoutError:
            alive = proc.poll()
            report.case("boot.window_home", "fail",
                        "No NORT Home window within %ss (proc.poll=%r)" % (BOOT_TIMEOUT, alive))
            if alive is not None:
                raise RuntimeError("Bootstrap failed: exited %r" % alive)
            # still try a graceful close so no orphan remains
            s.graceful_close(proc)
            raise

        # --- Case 2: window inside the virtual screen ---------------------
        screen = s.Screen()
        r = s.rect(home)
        if screen.contains(r, margin=2):
            report.case("boot.window_on_screen", "pass",
                        "Home rect %r inside virtual screen" % (r,))
        else:
            report.case("boot.window_on_screen", "fail",
                        "Home rect %r escapes virtual screen" % (r,))

        # --- Case 3: visible child controls inside the window -------------
        wr = s.rect(home)
        bad = []
        for child in s.children_of(home):
            cr = s.rect(child)
            if not s.inside(cr, wr, margin=1):
                bad.append((s.klass(child), s.title(child), cr))
        if bad:
            report.case("ui.controls_inside_window", "fail",
                        "%d control(s) outside window bounds" % len(bad),
                        evidence=[str(b) for b in bad][:20])
        else:
            report.case("ui.controls_inside_window", "pass",
                        "All visible child controls are inside the window bounds")

        # --- Case 4: clean close ------------------------------------------
        code = s.graceful_close(proc)
        if code == 0:
            report.case("close.clean_exit", "pass", "Exit code 0 after WM_CLOSE")
        else:
            report.case("close.clean_exit", "fail", "Exit code %r" % code)

        # --- Case 5: residual processes ------------------------------------
        resid = s.residual_processes(exe, proc.pid, settle=float(args.settle))
        if resid is None:
            report.case("close.no_residual_processes", "pass",
                        "No NORT.exe process lingers after close")
        else:
            report.case("close.no_residual_processes", "fail",
                        "NORT.exe still running as pid %r" % resid)

    finally:
        if proc is not None and proc.poll() is None:
            for hwnd in s.windows_of(proc.pid):
                s.u.PostMessageW(hwnd, s.WM_CLOSE, 0, 0)
            try:
                proc.wait(timeout=20)
            except Exception:
                pass  # Never kill; report it and leave for inspection.

    path = report.write(Path(args.out) / "report_p0.json")
    print("Report:", path)
    summary = report.data["summary"]
    print("Summary: %s" % summary)
    return 0 if summary["failed"] == 0 else 1

if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True)
    ap.add_argument("--root", required=True, help="Fresh isolated root")
    ap.add_argument("--out", required=True, help="Output dir for reports")
    ap.add_argument("--settle", default="5")
    sys.exit(run(ap.parse_args()))
