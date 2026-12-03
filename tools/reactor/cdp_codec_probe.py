#!/usr/bin/env python3
"""CDP codec probe: inyecta un parche de MediaSource.addSourceBuffer antes de la
carga de la pagina y reporta el codec MSE que el reproductor realmente usa.

Uso:
  python cdp_codec_probe.py --port 9333 --url <url> [--duration 45] [--label nort]
Requiere Chromium/Chrome lanzado con --remote-debugging-port=<port>.
"""
import argparse
import json
import sys
import time
import urllib.request

import websocket

PATCH = r"""
window.__nc = window.__nc || [];
try {
  var orig = MediaSource.prototype.addSourceBuffer;
  MediaSource.prototype.addSourceBuffer = function (type) {
    var v = document.querySelector('video');
    var r = v && v.videoWidth ? v.videoWidth + 'x' + v.videoHeight : '?';
    var t = v ? v.currentTime.toFixed(1) : '?';
    window.__nc.push('addSourceBuffer ' + type + ' [res=' + r + ' t=' + t + ']');
    return orig.call(this, type);
  };
} catch (e) { window.__nc.push('patch-ERROR ' + e.message); }
window.__nlast = ''; window.__nflast = '';
setInterval(function () {
  var v = document.querySelector('video');
  if (!v) return;
  var s = 'video ' + v.videoWidth + 'x' + v.videoHeight +
          ' t=' + v.currentTime.toFixed(1) + ' paused=' + v.paused +
          ' ready=' + v.readyState;
  if (s !== window.__nlast) { window.__nlast = s; window.__nc.push(s); }
  try {
    var q = v.getVideoPlaybackQuality();
    var f = 'frames dropped=' + q.droppedVideoFrames +
            ' total=' + q.totalVideoFrames + ' t=' + v.currentTime.toFixed(1);
    if (f !== window.__nflast) { window.__nflast = f; window.__nc.push(f); }
  } catch (e) {}
}, 3000);
"""


class Cdp:
    def __init__(self, ws_url):
        self.ws = websocket.create_connection(ws_url, timeout=10)
        self.mid = 0

    def call(self, method, **params):
        self.mid += 1
        self.ws.send(json.dumps({"id": self.mid, "method": method, "params": params}))
        while True:
            msg = json.loads(self.ws.recv())
            if msg.get("id") == self.mid:
                if "error" in msg:
                    raise RuntimeError(msg["error"])
                return msg.get("result", {})


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", type=int, default=9333)
    ap.add_argument("--url", required=True)
    ap.add_argument("--duration", type=float, default=45)
    ap.add_argument("--label", default="probe")
    args = ap.parse_args()

    targets = json.loads(
        urllib.request.urlopen(
            f"http://127.0.0.1:{args.port}/json/list", timeout=5
        ).read()
    )
    page = next((t for t in targets if t.get("type") == "page"), None)
    if not page:
        print("no page target", file=sys.stderr)
        return 1

    cdp = Cdp(page["webSocketDebuggerUrl"])
    cdp.call("Page.enable")
    cdp.call("Runtime.enable")
    cdp.call("Page.addScriptToEvaluateOnNewDocument", source=PATCH)
    cdp.call("Page.navigate", url=args.url)

    seen = set()
    t0 = time.time()
    while time.time() - t0 < args.duration:
        time.sleep(3)
        try:
            res = cdp.call(
                "Runtime.evaluate",
                expression="JSON.stringify(window.__nc || [])",
                returnByValue=True,
            )
            items = json.loads(res.get("result", {}).get("value") or "[]")
        except Exception as e:
            print(f"[{args.label}] eval error: {e}")
            continue
        for it in items:
            if it not in seen:
                seen.add(it)
                print(f"{time.strftime('%H:%M:%S')} {it}", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
