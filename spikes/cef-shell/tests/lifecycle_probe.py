"""Integration probe restricted to the newly-created, blank benchmark fixture.
Never import into a personal browser test: confirmations apply only to this
known local HTML (no audio, calls, dirty form, downloads or external navigation).
"""
import ctypes as c
from ctypes import wintypes as w
import time
import benchmark_tree as tree
u=tree.u
u.SendMessageW.argtypes=[w.HWND,w.UINT,w.WPARAM,w.LPARAM]
u.SendMessageW.restype=c.c_ssize_t

def command(window,ident):
    if not u.PostMessageW(window,0x111,ident,u.GetDlgItem(window,ident)):raise c.WinError(c.get_last_error())

def named(proc,name,timeout=15):
    end=time.monotonic()+timeout
    while time.monotonic()<end:
        matches=[h for h in tree.windows(proc.pid) if tree.title(h)==name]
        if len(matches)==1:return matches[0]
        if proc.poll() is not None:raise RuntimeError("Owned browser exited")
        time.sleep(.05)
    raise RuntimeError("Expected owned fixture window unavailable: "+name)

def select_list(window,ident,index,notify=False):
    control=u.GetDlgItem(window,ident)
    if not control or u.SendMessageW(control,0x186,index,0)<0:raise RuntimeError("Fixture list selection failed")
    if notify:u.PostMessageW(window,0x111,ident|(1<<16),control)

def row(window,index):
    control=u.GetDlgItem(window,292)
    size=u.SendMessageW(control,0x18a,index,0)
    if size<0 or size>2048:raise RuntimeError("Invalid lifecycle row")
    text=c.create_unicode_buffer(size+1)
    u.SendMessageW(control,0x189,index,c.cast(text,c.c_void_p).value)
    return text.value

def cpu_snapshot(pid):
    a=tree.sample(pid);time.sleep(1);b=tree.sample(pid)
    previous={(p['pid'],p['created']):p['cpu_seconds'] for p in a['processes']}
    delta=sum(max(0,p['cpu_seconds']-previous[(p['pid'],p['created'])]) for p in b['processes'] if (p['pid'],p['created']) in previous)
    b['cpu_one_core_percent']=100*delta/(b['time']-a['time'])
    return b

def measure_unload(proc,count,active,page):
    if count<2 or len(page.hits)!=count:raise RuntimeError("Only fully-loaded, blank synthetic NORT fixtures may be unloaded")
    root=named(proc,f"NORT Browser | Feather fixture {active}")
    command(root,110)
    settings=named(proc,"NORT · Settings")
    select_list(settings,161,3,True)
    command(settings,164)
    panel=named(proc,"NORT · Feather Engine 2")
    command(panel,282)
    tabs=named(proc,"NORT · Tab lifecycle")
    # Real inactivity veto is exercised, never bypassed with a product flag.
    print("Owned synthetic fixture: waiting for the real inactivity veto",flush=True)
    time.sleep(31)
    if len(page.hits)!=count:raise RuntimeError("Unexpected fixture navigation")
    before=cpu_snapshot(proc.pid)
    start=time.perf_counter()
    for index in range(count):
        if index==active:continue
        current=row(tabs,index)
        if not current.startswith(f"Feather fixture {index}"):raise RuntimeError("Unexpected tab; refuse consent")
        select_list(tabs,292,index)
        command(tabs,295)
        confirm=named(proc,"NORT · Confirm manual unload")
        command(confirm,1)
        end=time.monotonic()+15
        while time.monotonic()<end:
            u.PostMessageW(tabs,0x113,1,0) # Refresh the existing panel, not a privileged browser bridge.
            if "Unloaded" in row(tabs,index):break
            time.sleep(.1)
        else:raise RuntimeError("CEF did not confirm the requested unload")
    action_ms=(time.perf_counter()-start)*1000
    time.sleep(2)
    unloaded=cpu_snapshot(proc.pid)
    if u.SendMessageW(u.GetDlgItem(root,105),0x1304,0,0)!=count:raise RuntimeError("Unloading lost tab metadata")
    target=(active+1)%count
    previous_hits=page.counts.get(str(target),0)
    recovered_start=time.perf_counter()
    u.PostMessageW(root,0x8001,2,0)
    end=time.monotonic()+15
    while time.monotonic()<end:
        if tree.title(root)==f"NORT Browser | Feather fixture {target}" and page.counts.get(str(target),0)==previous_hits+1:break
        time.sleep(.025)
    else:raise RuntimeError("Unloaded tab did not recover by a real navigation")
    recovery_ms=(time.perf_counter()-recovered_start)*1000
    return {'loaded_tabs_before':count,'unloaded_tabs':count-1,'loaded_tabs_after':1,
            'before':before,'after':unloaded,'batch_close_ms':action_ms,
            'recovery_ms':recovery_ms,'recovered_slot':target,'metadata_count':count,
            'limitations':['Known blank synthetic HTML only; no unsaved work or media',
                           'URL/title/order only; this is not form or back-forward restoration',
                           'One-second CPU samples; not an idle benchmark; no GPU measurement']}
