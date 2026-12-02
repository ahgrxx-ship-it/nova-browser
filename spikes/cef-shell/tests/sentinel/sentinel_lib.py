"""Sentinel QA library. Shared Win32 helpers for NORT automated tests.

Rules (from AGENTS.md / mission-030):
- Synthetic profiles only. Never touch personal data or credentials.
- Only test against freshly-created fixture roots.
- Tests read and drive the browser via Win32; they never bridge into CEF
  internals beyond what the product exposes.
"""
import ctypes as c
from ctypes import wintypes as w
import json
import os
import subprocess
import time
from pathlib import Path

k = c.WinDLL("kernel32", use_last_error=True)
u = c.WinDLL("user32", use_last_error=True)
g = c.WinDLL("gdi32", use_last_error=True)
ps = c.WinDLL("psapi", use_last_error=True)

ENUM = c.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
u.EnumWindows.argtypes = [ENUM, w.LPARAM]
u.EnumChildWindows.argtypes = [w.HWND, ENUM, w.LPARAM]
u.GetWindowThreadProcessId.argtypes = [w.HWND, c.POINTER(w.DWORD)]
u.GetWindowRect.argtypes = [w.HWND, c.POINTER(w.RECT)]
u.GetClientRect.argtypes = [w.HWND, c.POINTER(w.RECT)]
u.GetWindowTextW.argtypes = [w.HWND, w.LPWSTR, c.c_int]
u.GetClassNameW.argtypes = [w.HWND, w.LPWSTR, c.c_int]
u.IsWindowVisible.argtypes = [w.HWND]
u.IsWindowEnabled.argtypes = [w.HWND]
u.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]
u.SendMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]
u.SendMessageW.restype = c.c_ssize_t
u.SetForegroundWindow.argtypes = [w.HWND]
u.GetDlgItem.argtypes = [w.HWND, c.c_int]
u.GetDlgItem.restype = w.HWND
g.CreateCompatibleDC.argtypes = [w.HDC]
g.CreateCompatibleBitmap.argtypes = [w.HDC, c.c_int, c.c_int]
g.SelectObject.argtypes = [w.HDC, w.HGDIOBJ]
g.BitBlt.argtypes = [w.HDC, c.c_int, c.c_int, c.c_int, c.c_int, w.HDC, c.c_int, c.c_int, w.DWORD]
g.GetDIBits.argtypes = [w.HDC, w.HBITMAP, w.UINT, w.UINT, c.c_void_p, c.c_void_p, w.UINT]
g.DeleteObject.argtypes = [w.HGDIOBJ]
g.DeleteDC.argtypes = [w.HDC]
u.GetWindowDC.argtypes = [w.HWND]
u.GetWindowDC.restype = w.HDC
u.ReleaseDC.argtypes = [w.HWND, w.HDC]
k.OpenProcess.restype = w.HANDLE
k.OpenProcess.argtypes = [w.DWORD, w.BOOL, w.DWORD]
k.CreateToolhelp32Snapshot.argtypes = [w.DWORD, w.DWORD]
k.CreateToolhelp32Snapshot.restype = w.HANDLE
k.CloseHandle.argtypes = [w.HANDLE]
ps.GetProcessMemoryInfo.argtypes = [w.HANDLE, c.c_void_p, w.DWORD]

WM_CLOSE = 0x0010
WM_COMMAND = 0x0111
WM_KEYDOWN = 0x0100
WM_KEYUP = 0x0101
WM_SYSKEYDOWN = 0x0104
WM_SYSKEYUP = 0x0105
VK_F11 = 0x7A
VK_CONTROL = 0x11
VK_MENU = 0x12
VK_SHIFT = 0x10
VK_ESCAPE = 0x1B
SC_ZOOM_MIN = 0xF120
SC_ZOOM_MAX = 0xF130
SC_RESTORE = 0xF120
SC_MAXIMIZE = 0xF030
SC_SCREENSAVE_STOP = 0xF140

SW_MAXIMIZE = 3
SW_RESTORE = 9
SW_SHOWMAXIMIZED = 3

u.ShowWindow.argtypes = [w.HWND, c.c_int]

def _text(fn, hwnd, size=512):
    buf = c.create_unicode_buffer(size)
    fn(hwnd, buf, size)
    return buf.value

def title(hwnd):
    return _text(u.GetWindowTextW, hwnd)

def klass(hwnd):
    return _text(u.GetClassNameW, hwnd)

def windows_of(pid, nort_only=False, visible_only=True):
    found = []
    @ENUM
    def inspect(hwnd, _):
        ident = w.DWORD()
        u.GetWindowThreadProcessId(hwnd, c.byref(ident))
        if ident.value != pid:
            return True
        if visible_only and not u.IsWindowVisible(hwnd):
            return True
        if nort_only and klass(hwnd) != "NortCefPrototype":
            return True
        found.append(hwnd)
        return True
    u.EnumWindows(inspect, 0)
    return found

def children_of(hwnd, visible_only=True):
    found = []
    @ENUM
    def inspect(child, _):
        if not visible_only or u.IsWindowVisible(child):
            found.append(child)
        return True
    u.EnumChildWindows(hwnd, inspect, 0)
    return found

def rect(hwnd):
    r = w.RECT()
    if not u.GetWindowRect(hwnd, c.byref(r)):
        raise c.WinError(c.get_last_error())
    return r.left, r.top, r.right, r.bottom

def client_rect(hwnd):
    r = w.RECT()
    if not u.GetClientRect(hwnd, c.byref(r)):
        raise c.WinError(c.get_last_error())
    return r.left, r.top, r.right, r.bottom

def rects_overlap(a, b, margin=0):
    ax, ay, ax2, ay2 = a
    bx, by, bx2, by2 = b
    return (ax < bx2 - margin and bx < ax2 - margin
            and ay < by2 - margin and by < ay2 - margin)

def inside(inner, outer, margin=0):
    ix, iy, ix2, iy2 = inner
    ox, oy, ox2, oy2 = outer
    return (ix >= ox - margin and iy >= oy - margin
            and ix2 <= ox2 + margin and iy2 <= oy2 + margin)

class Screen:
    """Virtual-screen bounds and per-monitor DPI awareness helpers."""
    def __init__(self):
        self.left = c.windll.user32.GetSystemMetrics(76)
        self.top = c.windll.user32.GetSystemMetrics(77)
        self.right = c.windll.user32.GetSystemMetrics(78)
        self.bottom = c.windll.user32.GetSystemMetrics(79)

    def contains(self, r, margin=0):
        return inside(r, (self.left, self.top, self.right, self.bottom), margin)

def screenshot(hwnd, out_path):
    """Print-window capture of a specific window to a PNG via GDI."""
    import struct
    x, y, x2, y2 = rect(hwnd)
    wpx, hpx = x2 - x, y2 - y
    hdc = u.GetWindowDC(hwnd)
    mem = g.CreateCompatibleDC(hdc)
    bmp = g.CreateCompatibleBitmap(hdc, wpx, hpx)
    g.SelectObject(mem, bmp)
    # WM_PRINT client area + non-client into the compatible bitmap
    PRF_CLIENT = 1
    PRF_NONCLIENT = 2
    mem_ptr = c.c_void_p(mem).value
    u.SendMessageW(hwnd, 0x317, PRF_CLIENT | PRF_NONCLIENT, mem_ptr)  # WM_PRINT
    # Save raw DIB (BMP) and convert to PNG lazily by the caller if Pillow is present.
    class BMI(c.Structure):
        _fields_ = [("biSize", w.DWORD), ("biWidth", w.LONG), ("biHeight", w.LONG),
                    ("biPlanes", w.WORD), ("biBitCount", w.WORD), ("biCompression", w.DWORD),
                    ("biSizeImage", w.DWORD), ("biXPelsPerMeter", w.LONG),
                    ("biYPelsPerMeter", w.LONG), ("biClrUsed", w.DWORD), ("biClrImportant", w.DWORD)]
    bmi = BMI()
    bmi.biSize = c.sizeof(BMI)
    bmi.biWidth = wpx
    bmi.biHeight = hpx
    bmi.biPlanes = 1
    bmi.biBitCount = 32
    bmi.biCompression = 0
    buf = c.create_string_buffer(wpx * hpx * 4)
    g.GetDIBits(mem, bmp, 0, hpx, buf, c.byref(bmi), 0)
    out_path = Path(out_path)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    _write_bmp_then_png(out_path, buf.raw, wpx, hpx)
    g.DeleteObject(bmp)
    g.DeleteDC(mem)
    g.ReleaseDC = None  # placeholder removed; release uses user32
    u.ReleaseDC(hwnd, hdc)
    return str(out_path)

def _write_bmp_then_png(path, raw, wpx, hpx):
    try:
        from PIL import Image
        img = Image.frombytes("RGBA", (wpx, hpx), raw)
        img.save(str(path.with_suffix(".png")))
    except Exception:
        # BMP fallback: 32-bit bottom-up rows are what GetDIBits returned inverted.
        import struct
        hdr = b"BM" + struct.pack("<IHHI", 54 + len(raw), 0, 0, 54 + 40)
        info = struct.pack("<IiiHHIIiiII", 40, wpx, hpx, 1, 32, 0, len(raw), 0, 0, 0, 0)
        # PIL was absent; flip rows for top-down BMP
        row = wpx * 4
        flipped = b"".join(raw[i:i + row] for i in range(len(raw) - row, -1, -row))
        path.with_suffix(".bmp").write_bytes(hdr + info + flipped)
    return path

def key(hwnd, vk, with_ctrl=False, with_shift=False, with_alt=False):
    def down(vk, sys=False):
        u.PostMessageW(hwnd, WM_SYSKEYDOWN if sys else WM_KEYDOWN, vk, 0)
    def up(vk, sys=False):
        u.PostMessageW(hwnd, WM_SYSKEYUP if sys else WM_KEYUP, vk, 0)
    mods = []
    if with_ctrl:
        mods.append((VK_CONTROL, False))
    if with_shift:
        mods.append((VK_SHIFT, False))
    if with_alt:
        mods.append((VK_MENU, True))
    for m, sys in mods:
        down(m, sys)
    down(vk, with_alt)
    up(vk, with_alt)
    for m, sys in reversed(mods):
        up(m, sys)

def wait(predicate, timeout=15, interval=0.05, message="condition"):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        if predicate():
            return True
        time.sleep(interval)
    raise TimeoutError("Timed out waiting for " + message)

def _exe_path(pid):
    """Return the image path of a PID using psapi.GetModuleFileNameExW."""
    hproc = k.OpenProcess(0x1000, False, pid)  # PROCESS_QUERY_LIMITED_INFORMATION
    if not hproc:
        return None
    try:
        buf = c.create_unicode_buffer(1024)
        # QueryFullProcessImageNameW is in kernel32 and does not need psapi.
        k.QueryFullProcessImageNameW.argtypes = [w.HANDLE, w.DWORD, w.LPWSTR, c.POINTER(w.DWORD)]
        k.QueryFullProcessImageNameW.restype = w.BOOL
        size = w.DWORD(1024)
        if k.QueryFullProcessImageNameW(hproc, 0, buf, c.byref(size)):
            return buf.value
        return None
    finally:
        k.CloseHandle(hproc)


def process_tree_root(exe_path):
    """Return the PID of a root process whose image path matches exe_path, if running."""
    exe = Path(exe_path).resolve()
    class PE(c.Structure):
        _fields_ = [("size", w.DWORD), ("usage", w.DWORD), ("pid", w.DWORD),
                    ("heap", c.c_size_t), ("module", w.DWORD), ("threads", w.DWORD),
                    ("parent", w.DWORD), ("priority", w.LONG), ("flags", w.DWORD),
                    ("exe", w.WCHAR * 260)]
    snap = k.CreateToolhelp32Snapshot(2, 0)
    if snap == c.c_void_p(-1).value:
        raise c.WinError(c.get_last_error())
    e = PE(); e.size = c.sizeof(e)
    k.Process32FirstW.argtypes = k.Process32NextW.argtypes = [w.HANDLE, c.POINTER(PE)]
    result = None
    try:
        valid = k.Process32FirstW(snap, c.byref(e))
        while valid:
            try:
                if e.exe and e.exe.casefold() == exe.name.casefold():
                    image = _exe_path(e.pid)
                    if image is None or Path(image).resolve() == exe:
                        result = e.pid
                        break
            except Exception:
                pass
            valid = k.Process32NextW(snap, c.byref(e))
    finally:
        k.CloseHandle(snap)
    return result

def launch(exe_path, env_extra=None, cwd=None):
    exe = Path(exe_path).resolve()
    env = dict(os.environ)
    if env_extra:
        env.update(env_extra)
    proc = subprocess.Popen([str(exe)], cwd=str(cwd or exe.parent), env=env)
    return proc

def graceful_close(proc, timeout=20):
    """Close all visible owned windows; require a clean exit, never kill."""
    for hwnd in windows_of(proc.pid):
        u.PostMessageW(hwnd, WM_CLOSE, 0, 0)
    try:
        proc.wait(timeout=timeout)
    except subprocess.TimeoutExpired:
        raise RuntimeError("Browser did not close cleanly within %ss (retained for inspection)" % timeout)
    return proc.returncode

def residual_processes(exe_path, after_pid, settle=5):
    """After a clean close, wait and check whether any process of the exe or its
    children (by image path) still lingers."""
    time.sleep(settle)
    return process_tree_root(exe_path)

class Report:
    """JSON test report collector."""
    def __init__(self, name, root_dir):
        self.data = {"suite": name, "started": time.strftime("%Y-%m-%dT%H:%M:%S"),
                     "cases": [], "environment": {}}
        self.root = Path(root_dir)

    def env_info(self, exe, kind):
        self.data["environment"] = {
            "exe": str(exe), "kind": kind, "os": os.name,
            "machine": os.environ.get("COMPUTERNAME", "unknown"),
        }

    def case(self, name, status, detail=None, evidence=None):
        self.data["cases"].append({"name": name, "status": status,
                                   "detail": detail or "", "evidence": evidence or []})

    def write(self, filename):
        self.data["finished"] = time.strftime("%Y-%m-%dT%H:%M:%S")
        passed = sum(1 for x in self.data["cases"] if x["status"] == "pass")
        failed = sum(1 for x in self.data["cases"] if x["status"] == "fail")
        self.data["summary"] = {"passed": passed, "failed": failed,
                                "total": len(self.data["cases"])}
        path = self.root / filename
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(json.dumps(self.data, indent=2), encoding="utf-8")
        return str(path)

def fixture_profile(root):
    """Create a synthetic NORT profile under an isolated root."""
    profile = Path(root) / "storage" / "NORT Browser"
    profile.mkdir(parents=True, exist_ok=True)
    ini = profile / "profiles.ini"
    if not ini.exists():
        ini.write_text("[Language]\ndefault=en\n[Welcome]\nState=complete\n",
                       encoding="utf-16")
    return profile
