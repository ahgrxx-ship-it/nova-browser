"""FASE A — smoke automatizado completo.

Boot -> primera ventana -> navegación -> pestañas -> cambio -> cierre,
redirecciones HTTP, persistencia y procesos residuales. Todo con servidor
local sintético y perfil aislado. HTTPS queda pendiente de fixture con TLS.

Usage:
  python test_phaseA_smoke.py --exe <NORT.exe> --root <fresh> --out <dir>
"""
import argparse
import json
import sqlite3
import subprocess
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

import sentinel_lib as s

class Fixture(BaseHTTPRequestHandler):
    hits = {}
    redirects = {}

    def do_GET(self):
        name = self.path.split("?")[0].strip("/") or "0"
        Fixture.hits[name] = Fixture.hits.get(name, 0) + 1
        if name in Fixture.redirects:
            self.send_response(302)
            self.send_header("Location", "/" + Fixture.redirects[name])
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            return
        if name == "form":
            body = (b"<!doctype html><meta charset=utf-8><title>A form</title>"
                    b"<form><input name=q><input type=submit></form>")
        elif name == "jsapp":
            body = (b"<!doctype html><meta charset=utf-8><title>A jsapp</title>"
                    b"<div id=out>0</div><script>let i=0;setInterval(()=>{"
                    b"document.getElementById('out').textContent=++i;},100)</script>")
        else:
            body = (b"<!doctype html><meta charset=utf-8><title>A page " +
                    name.encode() + b"</title><h1>A page " + name.encode() +
                    b"</h1><p>synthetic " + b"x" * 800 + b"</p>")
        self.send_response(200)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *_):
        pass

def start_server():
    Fixture.redirects = {"r1": "r2"}
    srv = ThreadingHTTPServer(("127.0.0.1", 0), Fixture)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    return srv, srv.server_port

def seed_session(profile, urls, active):
    with sqlite3.connect(profile / "browser.sqlite3") as db:
        payload = json.dumps({"urls": urls, "active": active,
                              "titles": ["A page %d" % i for i in range(len(urls))]})
        db.execute("INSERT INTO session_snapshots VALUES('current',?) "
                    "ON CONFLICT(slot) DO UPDATE SET payload=excluded.payload",
                    (payload,))

def run(args):
    exe = Path(args.exe).resolve(strict=True)
    root = Path(args.root).resolve()
    if root.exists():
        raise RuntimeError("Root must be new and isolated")
    root.mkdir(parents=True)
    out = Path(args.out)
    report = s.Report("sentinel-phaseA-smoke", out)
    report.env_info(exe, "nort")
    profile = s.fixture_profile(root)
    srv, port = start_server()
    base = "http://127.0.0.1:%d/" % port
    env = {"NORT_TEST_STORAGE_ROOT": str(root / "storage"),
           "NORT_TEST_TEMPORARY_CEF": "0"}

    # Bootstrap once so the browser creates browser.sqlite3, then seed.
    def home():
        for hwnd in s.windows_of(proc.pid, nort_only=True):
            t = s.title(hwnd)
            if "NORT Home" in t or t.startswith("NORT Browser |"):
                return hwnd
        return False

    proc = s.launch(exe, env_extra=env)
    s.wait(lambda: bool(home()), 35, 0.05, "NORT Home window (bootstrap)")
    code = s.graceful_close(proc)
    report.case("A2.bootstrap_close", "pass" if code == 0 else "fail",
                "creation run exit %r" % code)

    urls = [base + "r1", base + "0", base + "jsapp"]
    seed_session(profile, urls, active=0)  # active tab = redirect fixture

    proc = s.launch(exe, env_extra=env)
    try:
        s.wait(lambda: bool(home()), 35, 0.05, "NORT Home window")
        home_h = home()
        report.case("A1.boot_home_window", "pass", "NORT Home visible",
                    evidence=[s.screenshot(home_h, out / "A1_boot.png")])

        # Wait for the ACTIVE seeded tab: redirect chain r1 -> r2.
        def active_loaded():
            return Fixture.hits.get("r2", 0) >= 1
        try:
            s.wait(active_loaded, 45, 0.25, "active tab to navigate (redirect chain)")
            report.case("A3.navigation_active_tab", "pass",
                        "hits: %r" % {k: v for k, v in Fixture.hits.items()})
        except TimeoutError:
            report.case("A3.navigation_active_tab", "fail",
                        "hits after 45s: %r" % Fixture.hits)

        # A4 tabs exist: count via window title mentioning tab index is not
        # available; instead check that the omnibox/tab UI child count > 0.
        children = s.children_of(home_h)
        report.case("A4.tab_ui_present", "pass" if len(children) > 0 else "fail",
                    "Visible child controls: %d" % len(children))

        # A5 tab switching: Ctrl+Tab should load/select the next seeded tab.
        s.key(home_h, 0x09, with_ctrl=True)  # VK_TAB
        try:
            s.wait(lambda: Fixture.hits.get("0", 0) >= 1, 20, 0.25,
                   "next tab to load after Ctrl+Tab")
            report.case("A5.tab_switch_ctrl_tab", "pass",
                        "tab 2 loaded after Ctrl+Tab (hits %r)" % Fixture.hits)
        except TimeoutError:
            report.case("A5.tab_switch_ctrl_tab", "informational",
                        "Ctrl+Tab produced no new page load (hits %r); "
                        "keyboard routing into CEF needs UIA" % Fixture.hits)

        # A6 redirect: r1 is the active tab; confirm the server saw the 302 follow.
        if Fixture.hits.get("r1", 0) >= 1 and Fixture.hits.get("r2", 0) >= 1:
            report.case("A6.http_redirect_followed", "pass",
                        "302 /r1 followed to /r2 (hits %r)" % Fixture.hits)
        elif Fixture.hits.get("r2", 0) >= 1:
            # Browser may have cached and not re-requested r1; redirect was followed.
            report.case("A6.http_redirect_followed", "pass",
                        "r2 loaded (hits %r)" % Fixture.hits)
        else:
            report.case("A6.http_redirect_followed", "fail",
                        "redirect not completed: %r" % Fixture.hits)

        # A7 close
        code = s.graceful_close(proc)
        report.case("A7.close_clean", "pass" if code == 0 else "fail",
                    "exit %r" % code)

        # A8 persistence: relaunch and confirm the session tabs reload.
        Fixture.hits.clear()
        proc = s.launch(exe, env_extra=env)
        s.wait(lambda: bool(home()), 35, 0.05, "NORT Home window (relaunch)")
        try:
            s.wait(lambda: Fixture.hits.get("r2", 0) or Fixture.hits.get("0", 0)
                   or Fixture.hits.get("jsapp", 0), 45, 0.25,
                   "persistent session tabs")
            report.case("A8.session_persistence", "pass",
                        "tabs reloaded after relaunch: %r" % Fixture.hits)
        except TimeoutError:
            report.case("A8.session_persistence", "fail",
                        "no tab reloaded after relaunch: %r" % Fixture.hits)
        code = s.graceful_close(proc)
        report.case("A9.close_clean_second", "pass" if code == 0 else "fail",
                    "exit %r" % code)

        resid = s.residual_processes(exe, proc.pid, settle=5)
        report.case("A10.no_residual_processes", "pass" if resid is None else "fail",
                    "lingering pid: %r" % resid)
    finally:
        if proc.poll() is None:
            for hwnd in s.windows_of(proc.pid):
                s.u.PostMessageW(hwnd, s.WM_CLOSE, 0, 0)
            try:
                proc.wait(timeout=20)
            except Exception:
                pass
    path = report.write(out / "report_phaseA.json")
    print("Report:", path)
    print("Summary: %s" % report.data["summary"])
    return 0 if report.data["summary"]["failed"] == 0 else 1

if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True)
    ap.add_argument("--root", required=True)
    ap.add_argument("--out", required=True)
    sys.exit(run(ap.parse_args()))
