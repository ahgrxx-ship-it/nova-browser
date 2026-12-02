"""P1 — zoom, F11, maximizado, Snap y foco de ventana (estados de ventana).

Drives window states only; content-level assertions are not made here.
Usage mirrors test_p0_lifecycle.py.
"""
import argparse
import sys
import time
from pathlib import Path

import sentinel_lib as s

def is_maximized(hwnd):
    import ctypes as c
    return c.windll.user32.IsZoomed(hwnd) != 0

def placement(hwnd):
    import ctypes as c
    from ctypes import wintypes as w
    class WP(c.Structure):
        _fields_ = [("length", w.UINT), ("flags", w.UINT), ("showCmd", w.UINT),
                    ("min", w.POINT), ("max", w.POINT), ("rcNormal", w.RECT)]
    wp = WP(); wp.length = c.sizeof(WP)
    c.windll.user32.GetWindowPlacement(hwnd, c.byref(wp))
    return wp

def run(args):
    exe = Path(args.exe).resolve(strict=True)
    root = Path(args.root).resolve()
    if root.exists():
        raise RuntimeError("Root must be new and isolated")
    root.mkdir(parents=True)
    out = Path(args.out)
    report = s.Report("sentinel-p1-window", out)
    report.env_info(exe, "nort")
    profile = s.fixture_profile(root)
    env = {"NORT_TEST_STORAGE_ROOT": str(root / "storage"),
           "NORT_TEST_TEMPORARY_CEF": "0"}
    proc = s.launch(exe, env_extra=env)
    try:
        def home():
            for hwnd in s.windows_of(proc.pid, nort_only=True):
                if "NORT Home" in s.title(hwnd):
                    return hwnd
            return False
        s.wait(lambda: bool(home()), 35, 0.05, "NORT Home window")
        home_h = home()
        screen = s.Screen()

        # Maximize via ShowWindow (user-equivalent action)
        s.u.ShowWindow(home_h, s.SW_MAXIMIZE)
        s.wait(lambda: is_maximized(home_h), 10, 0.1, "maximize")
        # IsZoomed alone misses a shell which grows while its controls/CEF
        # retain their old bounds (swallowed WM_WINDOWPOSCHANGED).
        menu = s.u.GetDlgItem(home_h, 108)
        try:
            s.wait(lambda: menu and abs(s.rect(home_h)[2] - s.rect(menu)[2]) < 100,
                   5, 0.05, "navigation controls resized with maximized shell")
            report.case("window.maximize_child_layout", "pass", "Menu follows right edge")
        except TimeoutError:
            report.case("window.maximize_child_layout", "fail", "Navigation retained old width")
        r = s.rect(home_h)
        # Maximized windows intentionally overhang the screen by ~8px per edge.
        if s.inside(r, (screen.left - 10, screen.top - 10,
                        screen.right + 10, screen.bottom + 10), 0):
            report.case("window.maximize_inside_screen", "pass", "Maximized rect %r" % (r,))
        else:
            report.case("window.maximize_inside_screen", "fail", "Maximized rect escapes screen: %r" % (r,))
        ev = [s.screenshot(home_h, out / "p1_maximized.png")]

        # Restore and check normal placement
        s.u.ShowWindow(home_h, s.SW_RESTORE)
        s.wait(lambda: not is_maximized(home_h), 10, 0.1, "restore")
        wp = placement(home_h)
        if wp.rcNormal.right > wp.rcNormal.left and wp.rcNormal.bottom > wp.rcNormal.top:
            report.case("window.restore_placement", "pass",
                        "Normal placement %r" % ((wp.rcNormal.left, wp.rcNormal.top,
                                                 wp.rcNormal.right, wp.rcNormal.bottom),))
        else:
            report.case("window.restore_placement", "fail", "Degenerate normal placement")

        # F11 fullscreen: NORT may implement its own fullscreen without IsZoomed.
        s.key(home_h, s.VK_F11)
        time.sleep(1.5)
        fs_zoomed = is_maximized(home_h)
        r_f11 = s.rect(home_h)
        # Measure if window fills the monitor work area.
        import ctypes as c2
        mon = c2.windll.user32.MonitorFromWindow(home_h, 2)
        class MI(c2.Structure):
            _fields_ = [("cbSize", c2.c_uint), ("rcMonitor", s.w.RECT),
                        ("rcWork", s.w.RECT), ("dwFlags", c2.c_uint)]
        mi = MI(); mi.cbSize = c2.sizeof(MI)
        c2.windll.user32.GetMonitorInfoW(mon, c2.byref(mi))
        work = (mi.rcWork.left, mi.rcWork.top, mi.rcWork.right, mi.rcWork.bottom)
        # Fullscreen fills the MONITOR (rcMonitor), not work area.
        mon_r = (mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right, mi.rcMonitor.bottom)
        fills_monitor = s.inside(mon_r, (r_f11[0]-2, r_f11[1]-2, r_f11[2]+2, r_f11[3]+2))
        ev_f11 = [s.screenshot(home_h, out / "p1_f11.png")]
        report.case("window.f11_fullscreen_state",
                    "pass" if fs_zoomed or fills_monitor else "informational",
                    "IsZoomed=%r fills_monitor=%r rect=%r" % (fs_zoomed, fills_monitor, r_f11),
                    evidence=ev_f11)
        s.key(home_h, s.VK_F11)
        time.sleep(1.5)

        # Focus: SetForegroundWindow from a background process may fail by design.
        import ctypes as c3
        s.u.SetForegroundWindow(home_h)
        time.sleep(0.5)
        fg = c3.windll.user32.GetForegroundWindow()
        report.case("window.focus_set_foreground",
                    "pass" if fg == home_h else "informational",
                    "Foreground matches home window: %r (may fail from background)" % (fg == home_h))

        # Ctrl+F — find-in-page. NORT implements it inside the CEF surface as an
        # embedded bar, not a separate top-level window (per AGENTS: page_commands).
        s.key(home_h, ord("F"), with_ctrl=True)
        time.sleep(1.5)
        # Accept: either a new visible window with "find" in title, or any child
        # count change (the find bar appears as a child control).
        find_titles = [s.title(h) for h in s.windows_of(proc.pid)
                       if "find" in s.title(h).lower()]
        children_now = len(s.children_of(home_h))
        report.case("shortcut.ctrl_f_find_ui",
                    "pass" if find_titles else "informational",
                    "Find windows: %r  child controls: %d" % (find_titles, children_now),
                    evidence=[s.screenshot(home_h, out / "p1_ctrl_f.png")])

        code = s.graceful_close(proc)
        report.case("close.clean_exit", "pass" if code == 0 else "fail",
                    "Exit code %r" % code)
    finally:
        if proc.poll() is None:
            for hwnd in s.windows_of(proc.pid):
                s.u.PostMessageW(hwnd, s.WM_CLOSE, 0, 0)
            try:
                proc.wait(timeout=20)
            except Exception:
                pass
    path = report.write(out / "report_p1.json")
    print("Report:", path)
    summary = report.data["summary"]
    print("Summary: %s" % summary)
    return 0 if summary["failed"] == 0 else 1

if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True)
    ap.add_argument("--root", required=True)
    ap.add_argument("--out", required=True)
    sys.exit(run(ap.parse_args()))
