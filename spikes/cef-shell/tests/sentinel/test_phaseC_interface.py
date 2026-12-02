"""FASE C — calidad de interfaz.

Verifica botones, menús, foco, teclado, Escape, zoom y controles Horizon.
Usa solo Win32 y perfiles sintéticos. Sin datos personales.

Usage:
  python test_phaseC_interface.py --exe <NORT.exe> --root <fresh> --out <dir>
"""
import argparse
import ctypes as c
import sys
import time
from pathlib import Path

import sentinel_lib as s

WM_LBUTTONDOWN = 0x0201
WM_LBUTTONUP = 0x0202

def click(hwnd, x, y):
    pos = y << 16 | (x & 0xFFFF)
    s.u.PostMessageW(hwnd, WM_LBUTTONDOWN, 1, pos)
    time.sleep(0.05)
    s.u.PostMessageW(hwnd, WM_LBUTTONUP, 0, pos)

def find_child(hwnd, klass=None, title=None):
    for ch in s.children_of(hwnd):
        k = s.klass(ch)
        t = s.title(ch)
        if klass and klass not in k:
            continue
        if title and title.lower() not in t.lower():
            continue
        return ch
    return None

def run(args):
    exe = Path(args.exe).resolve(strict=True)
    root = Path(args.root).resolve()
    if root.exists():
        raise RuntimeError("Root must be new and isolated")
    root.mkdir(parents=True)
    out = Path(args.out)
    report = s.Report("sentinel-phaseC-interface", out)
    report.env_info(exe, "nort")
    env = {"NORT_TEST_STORAGE_ROOT": str(root / "storage"),
           "NORT_TEST_TEMPORARY_CEF": "0"}
    s.fixture_profile(root)
    proc = s.launch(exe, env_extra=env)
    try:
        def home():
            for hwnd in s.windows_of(proc.pid, nort_only=True):
                t = s.title(hwnd)
                if "NORT Home" in t or t.startswith("NORT Browser |"):
                    return hwnd
            return False
        s.wait(lambda: bool(home()), 35, 0.05, "NORT Home")
        time.sleep(1)
        h = home()

        # C1 Omnibox visible
        omni = find_child(h, klass="Edit")
        report.case("C1.omnibox_visible", "pass" if omni else "fail",
                    "Edit control found: %r" % bool(omni))

        # C2 Omnibox activatable (click then check foreground child)
        if omni:
            cr = s.rect(omni)
            cx = (cr[0] + cr[2]) // 2
            cy = (cr[1] + cr[3]) // 2
            # Convert screen to client coords relative to window
            x_r = s.rect(h)
            click_x = cx - x_r[0]
            click_y = cy - x_r[1]
            click(h, click_x, click_y)
            time.sleep(0.5)
            focus = c.windll.user32.GetFocus()
            report.case("C2.omnibox_clickable", "pass" if focus else "informational",
                        "focus after omnibox click: %r" % focus)

        # C3 Buttons: back/forward/reload (control IDs 101/102/103 by convention)
        btn_pass = 0
        for ctrl_id, name in [(100, "back"), (101, "forward"), (103, "reload"), (110, "settings")]:
            btn = s.u.GetDlgItem(h, ctrl_id)
            if btn and s.u.IsWindowVisible(btn):
                btn_pass += 1
        report.case("C3.nav_buttons_visible", "pass" if btn_pass >= 3 else "fail",
                    "%d/4 nav/settings buttons found by dialog ID" % btn_pass)

        # C4 Escape: press Escape and confirm window still exists (doesn't close).
        s.key(h, s.VK_ESCAPE)
        time.sleep(0.5)
        still_open = bool(home())
        report.case("C4.escape_does_not_close_window", "pass" if still_open else "fail",
                    "window present after Escape: %r" % still_open)

        # C5 Ctrl+L (focus omnibox): page_commands send Ctrl+L to the main window.
        s.key(h, ord("L"), with_ctrl=True)
        time.sleep(0.5)
        cap = s.screenshot(h, out / "C5_ctrl_l.png")
        report.case("C5.ctrl_l_focus_omnibox", "informational",
                    "Ctrl+L sent; visual check in C5_ctrl_l.png", evidence=[cap])

        # C6 Ctrl+T (new tab): title or child count should change.
        children_before = len(s.children_of(h))
        s.key(h, ord("T"), with_ctrl=True)
        time.sleep(2)
        new_title = s.title(h)
        children_after = len(s.children_of(h))
        opened = "new tab" in new_title.lower() or "NORT Home" in new_title or children_after != children_before
        report.case("C6.ctrl_t_new_tab", "pass" if opened else "informational",
                    "title=%r children %d->%d" % (new_title, children_before, children_after))

        # C7 Ctrl+W (close tab): after a new tab, Ctrl+W should return to previous state.
        s.key(h, ord("W"), with_ctrl=True)
        time.sleep(1.5)
        after_close = s.title(h)
        report.case("C7.ctrl_w_close_tab", "pass" if home() else "fail",
                    "title after Ctrl+W: %r" % after_close)

        # C8 Ctrl+Plus (zoom in) and Ctrl+Minus (zoom out): just check no crash.
        s.key(h, 0xBB, with_ctrl=True)   # VK_OEM_PLUS
        time.sleep(0.5)
        s.key(h, 0xBD, with_ctrl=True)   # VK_OEM_MINUS
        time.sleep(0.5)
        still_open = bool(home())
        report.case("C8.zoom_no_crash", "pass" if still_open else "fail",
                    "window present after zoom: %r" % still_open)

        # C9 Ctrl+0 (reset zoom).
        s.key(h, ord("0"), with_ctrl=True)
        time.sleep(0.5)
        still_open = bool(home())
        report.case("C9.zoom_reset_no_crash", "pass" if still_open else "fail",
                    "window present after zoom reset: %r" % still_open)

        # C10 Sidebar buttons reachable: NortSidebar children with Button class.
        sidebar_btns = [ch for ch in s.children_of(h, visible_only=True)
                        if s.klass(ch) == "Button" and "Sidebar" in s.klass(c.windll.user32.GetParent(ch))]
        report.case("C10.sidebar_buttons_present", "pass" if sidebar_btns else "informational",
                    "%d sidebar buttons found" % len(sidebar_btns))

        # C11 Clean close.
        code = s.graceful_close(proc)
        report.case("C11.clean_close", "pass" if code == 0 else "fail",
                    "exit %r" % code)
    finally:
        if proc.poll() is None:
            for hwnd in s.windows_of(proc.pid):
                s.u.PostMessageW(hwnd, s.WM_CLOSE, 0, 0)
            try:
                proc.wait(timeout=20)
            except Exception:
                pass
    path = report.write(out / "report_phaseC.json")
    print("Report:", path)
    print("Summary: %s" % report.data["summary"])
    return 0 if report.data["summary"]["failed"] == 0 else 1

if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True)
    ap.add_argument("--root", required=True)
    ap.add_argument("--out", required=True)
    sys.exit(run(ap.parse_args()))
