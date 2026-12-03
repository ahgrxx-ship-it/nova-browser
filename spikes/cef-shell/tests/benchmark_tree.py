"""Isolated Windows tree benchmark. No personal profile, credentials or GPU claims.
Run with --help. Results cover synthetic equivalent pages, not multimedia.
"""
import argparse
import ctypes as c
from ctypes import wintypes as w
import json
import os
from pathlib import Path
import sqlite3
import subprocess
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

k = c.WinDLL("kernel32", use_last_error=True)
u = c.WinDLL("user32", use_last_error=True)
ps = c.WinDLL("psapi", use_last_error=True)
class Entry(c.Structure):
    _fields_ = [("size",w.DWORD),("usage",w.DWORD),("pid",w.DWORD),
                ("heap",c.c_size_t),("module",w.DWORD),("threads",w.DWORD),
                ("parent",w.DWORD),("priority",w.LONG),("flags",w.DWORD),
                ("exe",w.WCHAR*260)]
class Memory(c.Structure):
    _fields_ = [("cb",w.DWORD),("faults",w.DWORD)] + [(n,c.c_size_t) for n in
        ("peak_ws","ws","peak_pool","pool","peak_nonpool","nonpool","commit","peak_commit","private")]
class SystemMemory(c.Structure):
    _fields_ = [("length",w.DWORD),("load",w.DWORD)] + [(n,c.c_ulonglong) for n in
        ("total","available","page_total","page_available","virtual_total","virtual_available","extended")]
k.CreateToolhelp32Snapshot.argtypes=[w.DWORD,w.DWORD];k.CreateToolhelp32Snapshot.restype=w.HANDLE
k.Process32FirstW.argtypes=k.Process32NextW.argtypes=[w.HANDLE,c.POINTER(Entry)]
k.OpenProcess.argtypes=[w.DWORD,w.BOOL,w.DWORD];k.OpenProcess.restype=w.HANDLE
k.CloseHandle.argtypes=[w.HANDLE]
k.GetProcessTimes.argtypes=[w.HANDLE]+[c.POINTER(w.FILETIME)]*4
ps.GetProcessMemoryInfo.argtypes=[w.HANDLE,c.POINTER(Memory),w.DWORD]
k.GlobalMemoryStatusEx.argtypes=[c.POINTER(SystemMemory)]
k.GetActiveProcessorCount.argtypes=[w.WORD];k.GetActiveProcessorCount.restype=w.DWORD
ENUM=c.WINFUNCTYPE(w.BOOL,w.HWND,w.LPARAM)
u.EnumWindows.argtypes=[ENUM,w.LPARAM]
u.GetWindowThreadProcessId.argtypes=[w.HWND,c.POINTER(w.DWORD)]
u.GetDlgItem.argtypes=[w.HWND,c.c_int];u.GetDlgItem.restype=w.HWND
u.GetWindowTextW.argtypes=[w.HWND,w.LPWSTR,c.c_int]
u.IsWindowVisible.argtypes=u.IsWindowEnabled.argtypes=[w.HWND]
u.PostMessageW.argtypes=[w.HWND,w.UINT,w.WPARAM,w.LPARAM]
u.SendMessageTimeoutW.argtypes=[w.HWND,w.UINT,w.WPARAM,w.LPARAM,w.UINT,w.UINT,c.POINTER(c.c_size_t)]
def ticks(t): return (t.dwHighDateTime<<32)|t.dwLowDateTime

def tree(root):
    snapshot=k.CreateToolhelp32Snapshot(2,0)
    if snapshot == c.c_void_p(-1).value: raise c.WinError(c.get_last_error())
    entries=[];e=Entry();e.size=c.sizeof(e)
    try:
        valid=k.Process32FirstW(snapshot,c.byref(e))
        while valid:
            entries.append((e.pid,e.parent));valid=k.Process32NextW(snapshot,c.byref(e))
    finally:k.CloseHandle(snapshot)
    ids={root}
    while True:
        added={pid for pid,parent in entries if parent in ids}-ids
        if not added: return ids
        ids.update(added)

def sample(root):
    private=working=cpu=0;details=[];missing=0
    for pid in tree(root):
        handle=k.OpenProcess(0x410,False,pid)
        if not handle:missing+=1;continue
        try:
            m=Memory();m.cb=c.sizeof(m);ts=[w.FILETIME() for _ in range(4)]
            if not ps.GetProcessMemoryInfo(handle,c.byref(m),m.cb):missing+=1;continue
            if not k.GetProcessTimes(handle,*[c.byref(t) for t in ts]):missing+=1;continue
            duration=(ticks(ts[2])+ticks(ts[3]))/10_000_000
            private+=m.private;working+=m.ws;cpu+=duration
            details.append({"pid":pid,"created":ticks(ts[0]),"private_bytes":m.private,
                            "working_set_bytes":m.ws,"cpu_seconds":duration})
        finally:k.CloseHandle(handle)
    system=SystemMemory();system.length=c.sizeof(system)
    if not k.GlobalMemoryStatusEx(c.byref(system)):raise c.WinError(c.get_last_error())
    return {"time":time.perf_counter(),"private_commit_bytes":private,"working_set_sum_bytes":working,
            "cpu_seconds":cpu,"processes":details,"missing_processes":missing,
            "system_total_bytes":system.total,"system_available_bytes":system.available,
            "system_memory_load_percent":system.load}

def types(root):
    """Classify each process in the owned tree by Chromium --type= from its
    command line. Used to reject a launcher-only (no renderer) sample."""
    ids=tree(root)
    if not ids:return {}
    script=("Get-CimInstance Win32_Process | "
            "Select-Object ProcessId,CommandLine | ConvertTo-Json -Compress")
    try:
        r=subprocess.run(["powershell","-NoProfile","-Command",script],
                         capture_output=True,text=True,timeout=40)
        data=json.loads(r.stdout) if r.stdout.strip() else []
        if isinstance(data,dict):data=[data]
    except Exception:
        return {}
    want=set(ids);out={}
    for d in data:
        pid=d.get("ProcessId")
        if pid not in want:continue
        cmd=d.get("CommandLine") or "";kind="browser"
        for k in ("renderer","gpu-process","utility","zygote","crashpad","ppapi"):
            if f"--type={k}" in cmd:kind=k;break
        out[pid]=kind
    return out

def windows(pid):
    found=[]
    @ENUM
    def inspect(hwnd,_):
        ident=w.DWORD();u.GetWindowThreadProcessId(hwnd,c.byref(ident))
        if ident.value==pid and u.IsWindowVisible(hwnd):found.append(hwnd)
        return True
    u.EnumWindows(inspect,0)
    # The Liquid shadow is another visible top-level window. It is not the
    # browser UI and has no address control. Preserve Chrome fallback ordering.
    u.GetClassNameW.argtypes=[w.HWND,w.LPWSTR,c.c_int]
    def priority(hwnd):
        name=c.create_unicode_buffer(128)
        u.GetClassNameW(hwnd,name,len(name))
        return 0 if name.value == "NortCefPrototype" else 1
    return sorted(found,key=priority)

def title(hwnd):
    text=c.create_unicode_buffer(512);u.GetWindowTextW(hwnd,text,len(text));return text.value

def close(proc):
    for hwnd in windows(proc.pid):u.PostMessageW(hwnd,0x10,0,0)
    try:proc.wait(timeout=20)
    except subprocess.TimeoutExpired:raise RuntimeError("Browser did not close normally; retained for inspection")
    if proc.returncode:raise RuntimeError("Browser exited unsuccessfully")

class Page(BaseHTTPRequestHandler):
    hits=set()
    counts={}
    def do_GET(self):
        name=self.path.split("?")[0].strip("/") or "0"
        if name.isdigit():
            self.hits.add(name);self.counts[name]=self.counts.get(name,0)+1
        body=("<!doctype html><meta charset=utf-8><title>Feather fixture "+name+
              "</title><style>body{font:18px system-ui;background:#101118;color:#f5f6fa}</style>"
              "<h1>Feather fixture "+name+"</h1><input aria-label='Test form'><p>"+
              "Equivalent synthetic content. "*500+"</p>").encode()
        self.send_response(200);self.send_header("Content-Type","text/html; charset=utf-8")
        self.send_header("Cache-Control","no-store");self.end_headers();self.wfile.write(body)
    def log_message(self,*_):pass

def run(args):
    root=args.root.resolve();exe=args.exe.resolve(strict=True)
    if root.exists():raise RuntimeError("Root must be new and isolated")
    root.mkdir(parents=True)
    server=ThreadingHTTPServer(("127.0.0.1",0),Page)
    threading.Thread(target=server.serve_forever,daemon=True).start()
    urls=[f"http://127.0.0.1:{server.server_port}/{i}" for i in range(args.tabs)]
    env=dict(os.environ,NORT_TEST_STORAGE_ROOT=str(root/"storage"),NORT_TEST_TEMPORARY_CEF="0")
    profile=root/"storage"/"NORT Browser"
    profile.mkdir(parents=True)
    (profile/"profiles.ini").write_text("[Language]\ndefault=en\n[Welcome]\nState=complete\n",encoding="utf-16")
    output=[]
    try:
        if args.kind=="nort":
            bootstrap=subprocess.Popen([str(exe)],cwd=exe.parent,env=env)
            deadline=time.monotonic()+35
            while time.monotonic()<deadline:
                ws=windows(bootstrap.pid)
                if ws and "NORT Home" in title(ws[0]) and u.IsWindowEnabled(u.GetDlgItem(ws[0],110)):break
                if bootstrap.poll() is not None:raise RuntimeError("Bootstrap failed")
                time.sleep(.05)
            else:raise RuntimeError("Bootstrap timeout")
            close(bootstrap)
        if args.kind=="chrome" and args.prepare_chrome:
            # Match NORT's untimed creation of a fresh profile before seeding a session.
            bootstrap=subprocess.Popen([str(exe),f"--user-data-dir={root/'chrome'}","--no-first-run","--no-default-browser-check","--new-window","about:blank"],cwd=exe.parent,env=env)
            deadline=time.monotonic()+30
            while time.monotonic()<deadline and not windows(bootstrap.pid):
                if bootstrap.poll() is not None:raise RuntimeError("Owned Chrome bootstrap exited")
                time.sleep(.1)
            if not windows(bootstrap.pid):raise RuntimeError("Owned Chrome bootstrap timeout")
            time.sleep(1);close(bootstrap)
        for repeat in range(args.repeats):
            if args.kind=="nort":
                with sqlite3.connect(profile/"browser.sqlite3") as db:
                    if db.execute("PRAGMA user_version").fetchone()[0] >= 5:
                        options=json.dumps({"mode":{"balanced":0,"memory":1,"fluent":2}[args.mode],"excluded":[]})
                        db.execute("INSERT INTO feather_options VALUES(1,?) ON CONFLICT(id) DO UPDATE SET payload=excluded.payload",(options,))
                    payload=json.dumps({"urls":urls,"active":args.tabs//2,"titles":[f"Feather fixture {i}" for i in range(args.tabs)]})
                    db.execute("INSERT INTO session_snapshots VALUES('current',?) ON CONFLICT(slot) DO UPDATE SET payload=excluded.payload",(payload,))
                argv=[str(exe)]
            else:
                argv=[str(exe),f"--user-data-dir={root/'chrome'}","--no-first-run","--no-default-browser-check","--new-window",*urls]
            Page.hits.clear();Page.counts.clear();started=time.perf_counter();proc=subprocess.Popen(argv,cwd=exe.parent,env=env)
            first_window=ui_ready=usable=None
            deadline=time.monotonic()+45
            while time.monotonic()<deadline:
                ws=windows(proc.pid)
                if ws:
                    if first_window is None:first_window=(time.perf_counter()-started)*1000
                    address=u.GetDlgItem(ws[0],103)
                    if ui_ready is None and (args.kind=="chrome" or (address and u.IsWindowEnabled(address) and u.IsWindowEnabled(u.GetDlgItem(ws[0],110)))):
                        ui_ready=(time.perf_counter()-started)*1000
                    if "Feather fixture" in title(ws[0]):usable=(time.perf_counter()-started)*1000;break
                if proc.poll() is not None:raise RuntimeError("Browser exited during startup")
                time.sleep(.025)
            if usable is None:close(proc);raise RuntimeError("First fixture did not become usable")
            if args.load_all:
                if args.kind=="nort":
                    hwnd=windows(proc.pid)[0]
                    for step in range(args.tabs):
                        selected=(args.tabs//2+step+1)%args.tabs
                        if not u.PostMessageW(hwnd,0x8001,2,0):raise RuntimeError("Cycle failed")
                        until=time.monotonic()+20
                        while time.monotonic()<until and title(hwnd)!=f"NORT Browser | Feather fixture {selected}":time.sleep(.025)
                        if title(hwnd)!=f"NORT Browser | Feather fixture {selected}":raise RuntimeError("Loaded-page cycle timeout")
                until=time.monotonic()+45
                while len(Page.hits)<args.tabs and time.monotonic()<until:time.sleep(.1)
            # Baseline validity guard (BASELINE-VALIDITY-01): reject a sample
            # unless a usable NortCefPrototype window with the fixture title is
            # present, every requested page was fetched, and at least one
            # renderer process exists. A launcher-only start yields no renderer
            # and must fail explicitly instead of reporting misleading CPU.
            ptypes=types(proc.pid)
            renderers=[pid for pid,kind in ptypes.items() if kind=="renderer"]
            if not renderers:
                close(proc);raise RuntimeError("No renderer process detected; only launcher/browser started, CPU sample rejected")
            if args.load_all and len(Page.hits)!=args.tabs:
                close(proc);raise RuntimeError(f"Requested {args.tabs} pages but only {len(Page.hits)} loaded; CPU sample rejected")
            time.sleep(2);a=sample(proc.pid);time.sleep(1);b=sample(proc.pid)
            # Match creation timestamps so exited/reused PIDs cannot distort CPU.
            previous={(p['pid'],p['created']):p['cpu_seconds'] for p in a['processes']}
            delta=sum(max(0,p['cpu_seconds']-previous[(p['pid'],p['created'])]) for p in b['processes'] if (p['pid'],p['created']) in previous)
            b.update(feather_mode=args.mode if args.kind=="nort" else None,repeat=repeat,window_ms=first_window,ui_ready_ms=ui_ready,first_fixture_ms=usable,
                     cpu_one_core_percent=100*delta/(b['time']-a['time']),loaded_pages=len(Page.hits),
                     renderer_processes=len(renderers),process_types={str(k):v for k,v in ptypes.items()},
                     prepared_profile=args.kind=="nort" or args.prepare_chrome,load_all_requested=args.load_all,all_requested_pages_loaded=len(Page.hits)==args.tabs)
            if args.idle_seconds:
                # Two samples around a settled interval; no polling loop or
                # working-set manipulation. Keep this distinct from startup CPU.
                time.sleep(5)
                idle_start=sample(proc.pid)
                time.sleep(args.idle_seconds)
                idle_end=sample(proc.pid)
                previous_idle={(p['pid'],p['created']):p['cpu_seconds'] for p in idle_start['processes']}
                idle_delta=sum(max(0,p['cpu_seconds']-previous_idle[(p['pid'],p['created'])]) for p in idle_end['processes'] if (p['pid'],p['created']) in previous_idle)
                cores=k.GetActiveProcessorCount(0xffff)
                elapsed=idle_end['time']-idle_start['time']
                after_ids={(p['pid'],p['created']) for p in idle_end['processes']}
                before_ids=set(previous_idle)
                b['idle']={'duration_seconds':elapsed,'logical_processors':cores,
                    'stable_endpoint_cohort':before_ids==after_ids and not idle_start['missing_processes'] and not idle_end['missing_processes'],
                    'new_processes_at_endpoint':len(after_ids-before_ids),'exited_processes_at_endpoint':len(before_ids-after_ids),
                    'limitations':['Endpoint sampling can miss short-lived processes; do not treat a changed cohort as a complete CPU rate'],
                    'cpu_one_core_percent':100*idle_delta/elapsed,
                    'cpu_machine_percent':100*idle_delta/elapsed/cores,
                    'before':idle_start,'after':idle_end}
            if args.verify_lazy:
                if args.kind != "nort" or args.tabs < 5:raise RuntimeError("Lazy check requires NORT 5/10/20")
                if len(Page.hits)!=1:raise RuntimeError(f"Expected one loaded page, observed {len(Page.hits)} in {args.mode} mode")
                hwnd=windows(proc.pid)[0];strip=u.GetDlgItem(hwnd,105);count=c.c_size_t()
                if not u.SendMessageTimeoutW(strip,0x1304,0,0,2,1000,c.byref(count)) or count.value!=args.tabs:
                    raise RuntimeError("Pending tab metadata missing from strip")
                active=args.tabs//2;selected=(active+1)%args.tabs
                switch_start=time.perf_counter()
                if not u.PostMessageW(hwnd,0x8001,2,0):raise RuntimeError("Cycle command failed")
                until=time.monotonic()+15
                while time.monotonic()<until and (title(hwnd)!=f"NORT Browser | Feather fixture {selected}" or str(selected) not in Page.hits):time.sleep(.025)
                if title(hwnd)!=f"NORT Browser | Feather fixture {selected}" or str(selected) not in Page.hits:raise RuntimeError("Pending activation failed")
                b["pending_activation_title_ms"]=(time.perf_counter()-switch_start)*1000
                if not u.PostMessageW(hwnd,0x8001,3,0):raise RuntimeError("Reverse cycle failed")
                until=time.monotonic()+10
                while time.monotonic()<until and title(hwnd)!=f"NORT Browser | Feather fixture {active}":time.sleep(.025)
                if title(hwnd)!=f"NORT Browser | Feather fixture {active}":raise RuntimeError("Loaded tab selection failed")
                if Page.counts.get(str(active))!=1:raise RuntimeError("Loaded tab was reloaded")
                b["pending_activation_verified"]=True
            if args.verify_unload:
                if args.kind!="nort" or not args.load_all:raise RuntimeError("Unload verification requires loaded NORT fixture pages")
                from lifecycle_probe import measure_unload
                b["manual_unload"]=measure_unload(proc,args.tabs,args.tabs//2,Page)
            output.append(b);close(proc)
            if args.verify_lazy or args.verify_unload:
                with sqlite3.connect(profile/"browser.sqlite3") as db:
                    saved=json.loads(db.execute("SELECT payload FROM session_snapshots WHERE slot='current'").fetchone()[0])
                if saved["urls"]!=urls or saved["active"]!=((args.tabs//2+1)%args.tabs if args.verify_unload else args.tabs//2) or len(saved.get("titles",[]))!=args.tabs:
                    raise RuntimeError("Closing with pending tabs lost order, URLs, titles or selection")
            (root/"results.json").write_text(json.dumps({"kind":args.kind,"tabs":args.tabs,"runs":output,
                "limitations":["Working sets sum shared pages; not unique RAM","Private commit is PrivateUsage, not an additional memory category","Chrome UI-ready is only a visible window proxy","GPU, video and input latency not measured","OS cache not cleared"]},indent=2))
        print(json.dumps({"kind":args.kind,"tabs":args.tabs,"runs":len(output),"results":str(root/"results.json")}))
    except Exception as error:
        # Keep unfavorable/incomplete numeric evidence without exception paths,
        # private URLs or page titles. The profile remains local for inspection.
        partial={"kind":args.kind,"tabs":args.tabs,"completed_runs":output,
            "error_type":type(error).__name__,"fixture_pages_seen":len(Page.hits),
            "fixture_request_counts":dict(Page.counts),"incomplete_sample":locals().get('b')}
        with (root/"partial-results.json").open('x',encoding='utf-8') as stream:
            json.dump(partial,stream,indent=2)
        raise
    finally:
        try:
            # A failed assertion must still close only the processes launched by
            # this isolated run. Never kill a renderer or touch another profile.
            for owned in (locals().get('proc'),locals().get('bootstrap')):
                if owned is not None and owned.poll() is None:close(owned)
        finally:server.shutdown();server.server_close()

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--exe",type=Path,required=True);p.add_argument("--kind",choices=("nort","chrome"),required=True)
    p.add_argument("--root",type=Path,required=True);p.add_argument("--tabs",type=int,choices=(1,5,10,20,50),default=5)
    p.add_argument("--repeats",type=int,choices=range(1,6),default=3)
    p.add_argument("--mode",choices=("balanced","memory","fluent"),default="balanced")
    p.add_argument("--idle-seconds",type=int,choices=range(2,121),default=0,help="Optional settled whole-tree CPU interval, separate from startup")
    p.add_argument("--prepare-chrome",action="store_true",help="Untimed initialization of a fresh, isolated Chrome profile, matching NORT preparation")
    p.add_argument("--load-all",action="store_true",help="Select every NORT fixture and wait for all requested HTTP pages; never call deferred work fully loaded")
    p.add_argument("--verify-unload",action="store_true",help="Confirm manual unload ONLY for this owned, blank synthetic fixture")
    p.add_argument("--verify-lazy",action="store_true",help="Assert deferred rendering, materialization and persistence")
    run(p.parse_args())
