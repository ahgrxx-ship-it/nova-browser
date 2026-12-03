"""Active-page CPU probe for NORT (M0076 Breakthrough).

Serves a local page with continuous requestAnimationFrame animation, periodic
programmatic scroll and a focused text input (a reproducible proxy for dynamic
sites like ChatGPT/Google). Launches NORT WITH the URL, samples the whole process
tree with the canonical probe, and closes only what it started (graceful first).

This is not a stack profiler and does not prove equivalent work. Evidence only.
"""
import argparse
import functools
import http.server
import json
import os
import subprocess
import threading
import time
from pathlib import Path

PAGE = """<!doctype html><meta charset=utf-8><title>NORT Active Probe</title>
<style>html,body{margin:0} #s{height:400px;width:120px;background:#eee}
#box{width:1400px;height:1400px;background:linear-gradient(#fff,#345)}
#a{position:fixed;top:0;left:0;width:200px;height:200px;background:#4af;border-radius:50%}</style>
<input id=i autofocus style="width:300px;font-size:18px"><div id=s></div><div id=box></div>
<div id=a></div><script>
const a=document.getElementById('a'),i=document.getElementById('i');
let t=0;function f(){t+=0.05;a.style.transform='translate('+(200+200*Math.sin(t))+'px,'+(200+200*Math.cos(t))+'px)';
requestAnimationFrame(f);}requestAnimationFrame(f);
setInterval(()=>{window.scrollBy(0,7);if(window.scrollY>1200)window.scrollTo(0,0);},16);
setInterval(()=>{i.value='nort active probe '+Date.now();},400);
</script>"""


class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, *_):
        pass

    def do_GET(self):
        body = PAGE.encode() if self.path in ("/", "/index.html") else b""
        self.send_response(200 if body else 404)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        if body:
            self.wfile.write(body)


def serve():
    httpd = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Handler))
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    return httpd, httpd.server_address[1]


def close_bounded(pid, grace=6.0):
    subprocess.run(["taskkill", "/PID", str(pid)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    deadline = time.monotonic() + grace
    while time.monotonic() < deadline:
        out = subprocess.run(["tasklist", "/FI", f"PID eq {pid}", "/NH"], capture_output=True, text=True).stdout
        if str(pid) not in out:
            return "graceful"
        time.sleep(0.25)
    subprocess.run(["taskkill", "/PID", str(pid), "/T", "/F"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return "forced"


def run(args):
    httpd, port = serve()
    url = f"http://127.0.0.1:{port}/"
    env = dict(os.environ, NORT_TEST_STORAGE_ROOT=str(Path(args.root) / "storage"),
               NORT_TEST_TEMPORARY_CEF="0")
    proc = subprocess.Popen([str(Path(args.exe)), url], cwd=str(Path(args.exe).parent), env=env)
    try:
        time.sleep(args.warmup)
        subprocess.run(["python", str(args.probe), "--pid", str(proc.pid),
                        "--seconds", str(args.seconds), "--output", str(args.output)], check=True)
        print(json.dumps({"url": url, "root_pid": proc.pid, "port": port}))
    finally:
        print(json.dumps({"close": close_bounded(proc.pid)}))
        httpd.shutdown()


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--exe", type=Path, required=True)
    p.add_argument("--root", type=Path, required=True)
    p.add_argument("--probe", type=Path, required=True)
    p.add_argument("--warmup", type=int, default=12)
    p.add_argument("--seconds", type=int, default=30)
    p.add_argument("--output", type=Path, required=True)
    run(p.parse_args())