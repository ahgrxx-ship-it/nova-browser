from http.server import BaseHTTPRequestHandler,HTTPServer
from pathlib import Path
import json,time
import argparse
parser=argparse.ArgumentParser(description='Optional local codec API probe; no media downloaded or security flags changed')
parser.add_argument('--output',type=Path,required=True)
out=parser.parse_args().output
if out.exists(): raise SystemExit('Choose a new evidence file')
page='''<!doctype html><meta charset="utf-8"><title>NORT codec capability fixture</title><style>body{background:#101118;color:#f5f6fa;font:18px Segoe UI;padding:40px}pre{white-space:pre-wrap}</style><h1>NORT codec capability fixture</h1><p>Reported API support; no playback or decoder claim.</p><pre id="result">Checking...</pre><script>
(async()=>{let v=document.createElement('video'),a=document.createElement('audio');let types={h264:'video/mp4; codecs="avc1.640028"',vp9:'video/webm; codecs="vp09.00.51.08"',av1:'video/webm; codecs="av01.0.09M.08"',aac:'audio/mp4; codecs="mp4a.40.2"'};let report={can_play:{},media_source:{}};for(let [k,t]of Object.entries(types)){report.can_play[k]=(k==='aac'?a:v).canPlayType(t);report.media_source[k]=MediaSource.isTypeSupported(t)};for(let k of ['h264','vp9','av1']){try{report[k]=await navigator.mediaCapabilities.decodingInfo({type:'file',video:{contentType:types[k],width:1920,height:1080,bitrate:8000000,framerate:60}})}catch(e){report[k]={unavailable:true}}};result.textContent=JSON.stringify(report,null,2);await fetch('/result',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(report)})})();</script>'''
class Fixture(BaseHTTPRequestHandler):
 def log_message(self,*args):pass
 def do_GET(self):
  data=page.encode();self.send_response(200);self.send_header('Content-Type','text/html; charset=utf-8');self.send_header('Cache-Control','no-store');self.end_headers();self.wfile.write(data)
 def do_POST(self):
  if self.path!='/result':self.send_error(404);return
  n=int(self.headers.get('Content-Length','0'))
  if not 0<n<=8192:self.send_error(400);return
  data=json.loads(self.rfile.read(n))
  with out.open('x',encoding='utf-8') as evidence:evidence.write(json.dumps(data,indent=2))
  self.send_response(204);self.end_headers()
server=HTTPServer(('127.0.0.1',0),Fixture);server.timeout=1
print('Fixture URL: http://127.0.0.1:%s/'%server.server_port,flush=True)
try:
 until=time.monotonic()+180
 while not out.exists() and time.monotonic()<until:server.handle_request()
 if out.exists():print(out.read_text(encoding='utf-8'),flush=True)
 else:print('No browser result received',flush=True)
finally:server.server_close()
