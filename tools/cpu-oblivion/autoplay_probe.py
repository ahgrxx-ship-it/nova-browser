"""Bounded active-playback probe for NORT (M0065 Titan).

Serves a local fixture page that autoplays a muted, looping 1080p H.264 clip and
SELF-REPORTS playback state (currentTime, video dimensions, decoded/dropped
frames, media error) to the local server. Launches the central NORT build WITH
the fixture URL as an argument, waits, then closes only the processes it started
(graceful first, forced only as a bounded fallback). Evidence is always kept.

Tree CPU is measured ONLY by reusing the canonical probe (pass --probe PATH); this
script never invents a second meter. Playback self-report is the proof of real
decode/composite work; a visible gpu-process alone proves nothing.
"""
import argparse
import functools
import http.server
import json
import os
import re
import subprocess
import threading
import time
from pathlib import Path

PAGE = """<!doctype html><meta charset=utf-8><title>NORT Titan Probe</title>
<style>html,body{margin:0;height:100%;background:#000}video{width:100%;height:100%}</style>
<video id=v autoplay muted loop playsinline preload=auto src="__SRC__"></video>
<script>
const v=document.getElementById('v');v.muted=true;
function snap(){const q=v.getVideoPlaybackQuality?v.getVideoPlaybackQuality():{};
 return {t:Math.round(performance.now()),currentTime:+v.currentTime.toFixed(3),
 duration:+(v.duration||0).toFixed(3),videoWidth:v.videoWidth,videoHeight:v.videoHeight,
 readyState:v.readyState,paused:v.paused,ended:v.ended,
 frames:q.totalVideoFrames||0,dropped:q.droppedVideoFrames||0,
 codecs:{h264:v.canPlayType('video/mp4; codecs="avc1.42E01E"'),
  aac:v.canPlayType('audio/mp4; codecs="mp4a.40.2"'),
  vp9:v.canPlayType('video/webm; codecs="vp9"'),
  av1:v.canPlayType('video/webm; codecs="av01.0.08M.08"')},
 error:v.error?v.error.code:null};}
v.play().catch(e=>{snap().error='play:'+e;});
setInterval(()=>{fetch('/stats',{method:'POST',body:JSON.stringify(snap())}).catch(()=>{});},1000);
</script>"""


class Handler(http.server.BaseHTTPRequestHandler):
    clip = None
    stats = None
    src_name = "/clip.mp4"
    mime = "video/mp4"

    def log_message(self, *_):
        pass

    def _send(self, code, body=b"", ctype="text/plain", extra=None):
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        for key, value in (extra or {}).items():
            self.send_header(key, value)
        self.end_headers()
        if body:
            self.wfile.write(body)

    def do_GET(self):
        if self.path in ("/", "/index.html"):
            self._send(200, PAGE.replace("__SRC__", self.src_name).encode(), "text/html; charset=utf-8")
        elif self.path == self.src_name:
            data = self.clip
            rng = self.headers.get("Range")
            m = rng and re.match(r"bytes=(\d+)-(\d*)", rng)
            if m:
                start = int(m.group(1))
                end = int(m.group(2)) if m.group(2) else len(data) - 1
                end = min(end, len(data) - 1)
                chunk = data[start:end + 1]
                self._send(206, chunk, self.mime,
                           {"Content-Range": f"bytes {start}-{end}/{len(data)}",
                            "Accept-Ranges": "bytes"})
            else:
                self._send(200, data, self.mime, {"Accept-Ranges": "bytes"})
        else:
            self._send(404)

    def do_POST(self):
        length = int(self.headers.get("Content-Length", 0))
        raw = self.rfile.read(length)
        if self.path == "/stats" and self.stats is not None:
            with open(self.stats, "a", encoding="utf-8") as handle:
                handle.write(raw.decode("utf-8", "replace") + "\n")
        self._send(204)


def serve(page_dir, clip, stats, src_name, mime):
    Handler.clip = clip
    Handler.stats = str(stats)
    Handler.src_name = src_name
    Handler.mime = mime
    handler = functools.partial(Handler)
    httpd = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    return httpd, httpd.server_address[1]


def close_bounded(pid, grace=6.0):
    """Graceful close first; force only if still alive after the grace window."""
    subprocess.run(["taskkill", "/PID", str(pid)], stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL)
    deadline = time.monotonic() + grace
    while time.monotonic() < deadline:
        probe = subprocess.run(["tasklist", "/FI", f"PID eq {pid}", "/NH"],
                               capture_output=True, text=True)
        if str(pid) not in probe.stdout:
            return "graceful"
        time.sleep(0.25)
    subprocess.run(["taskkill", "/PID", str(pid), "/T", "/F"], stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL)
    return "forced"


def playback_summary(stats_path):
    samples = []
    try:
        with open(stats_path, encoding="utf-8") as handle:
            for line in handle:
                line = line.strip()
                if line:
                    try:
                        samples.append(json.loads(line))
                    except json.JSONDecodeError:
                        pass
    except FileNotFoundError:
        return {"samples": 0, "error": "no stats reported"}
    if not samples:
        return {"samples": 0, "error": "no stats reported"}
    times = [s.get("currentTime", 0) for s in samples]
    frames = max(s.get("frames", 0) for s in samples)
    width = max(s.get("videoWidth", 0) for s in samples)
    height = max(s.get("videoHeight", 0) for s in samples)
    errors = [s.get("error") for s in samples if s.get("error")]
    return {"samples": len(samples),
            "currentTime_min": min(times), "currentTime_max": max(times),
            "currentTime_advanced": max(times) - min(times),
            "videoWidth": width, "videoHeight": height,
            "frames_max": frames, "errors": errors[:5],
            "codecs": samples[-1].get("codecs"),
            "playing": bool(frames > 0 and width > 0 and max(times) > min(times))}


def run(args):
    page_dir = Path(args.root)
    page_dir.mkdir(parents=True, exist_ok=True)
    clip = Path(args.clip).read_bytes()
    stats = page_dir / "stats.jsonl"
    httpd, port = serve(page_dir, clip, stats, args.src_name, args.mime)
    url = f"http://127.0.0.1:{port}/"
    env = dict(os.environ, NORT_TEST_STORAGE_ROOT=str(page_dir / "storage"),
               NORT_TEST_TEMPORARY_CEF="0")
    proc = subprocess.Popen([str(Path(args.exe)), url], cwd=str(Path(args.exe).parent), env=env)
    try:
        time.sleep(args.warmup)
        if args.probe:
            subprocess.run(["python", str(args.probe), "--pid", str(proc.pid),
                            "--seconds", str(args.seconds), "--output", str(args.output)],
                           check=True)
        else:
            time.sleep(args.seconds)
        summary = playback_summary(stats)
        summary.update({"url": url, "root_pid": proc.pid, "port": port})
        print(json.dumps(summary))
        if args.report:
            Path(args.report).write_text(json.dumps(summary, indent=2), encoding="utf-8")
    finally:
        result = close_bounded(proc.pid)
        print(json.dumps({"close": result}))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--exe", type=Path, required=True)
    p.add_argument("--root", type=Path, required=True)
    p.add_argument("--clip", type=Path, required=True)
    p.add_argument("--src-name", default="/clip.mp4")
    p.add_argument("--mime", default="video/mp4")
    p.add_argument("--warmup", type=int, default=15)
    p.add_argument("--seconds", type=int, default=15)
    p.add_argument("--probe", type=Path, help="canonical cpu_tree_probe.py to reuse")
    p.add_argument("--output", type=Path, help="tree CPU evidence (with --probe)")
    p.add_argument("--report", type=Path, help="playback summary JSON")
    run(p.parse_args())