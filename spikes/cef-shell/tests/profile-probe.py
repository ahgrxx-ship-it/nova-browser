"""Loopback-only synthetic storage probe. Prints the chosen port once."""
from http.server import BaseHTTPRequestHandler, HTTPServer

PAGE = b"""<!doctype html><title>Checking profile</title><script>
const saved = localStorage.getItem("nort-fixture") === "yes" &&
              document.cookie.split("; ").includes("nort_fixture=yes");
localStorage.setItem("nort-fixture", "yes");
document.cookie = "nort_fixture=yes; Max-Age=600; Path=/; SameSite=Strict";
document.title = saved ? "Fixture retained" : "Fixture fresh";
</script>"""

class Probe(BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(200)
        self.send_header("Content-Type", "text/html")
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(PAGE)

    def log_message(self, *args):
        pass

if __name__ == "__main__":
    with HTTPServer(("127.0.0.1", 0), Probe) as server:
        print(server.server_port, flush=True)
        server.serve_forever()
