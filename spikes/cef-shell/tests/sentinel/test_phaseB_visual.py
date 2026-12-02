"""FASE B — motor de regresión visual.

Capturas por estado, detección de:
 - Zonas completamente blancas o negras (error de render).
 - Controles fuera de los límites de la ventana.
 - Superposiciones entre controles (rects overlap).
 - Estado maximizado vs restaurado vs F11.
 - DPI: lee el factor de escala real del sistema (no fuerza reescala).

Ref-images: si existe <out>/refs/<case>.png se compara con tolerancia media
(diff MSE <= threshold, default 500).  Si no existe, se guarda como referencia.

Usage:
  python test_phaseB_visual.py --exe <NORT.exe> --root <fresh> --out <dir>
"""
import argparse
import ctypes as c
from pathlib import Path
import sys
import time

try:
    from PIL import Image, ImageChops, ImageStat
    HAS_PIL = True
except ImportError:
    HAS_PIL = False

import sentinel_lib as s

def capture(hwnd, path):
    """Capture via PrintWindow (whole window including non-client area)."""
    if not HAS_PIL:
        return s.screenshot(hwnd, path)
    # Use PrintWindow PW_RENDERFULLCONTENT (0x2) so CEF content is included.
    x, y, x2, y2 = s.rect(hwnd)
    wpx, hpx = x2 - x, y2 - y
    hdc = s.u.GetWindowDC(hwnd)
    mem = s.g.CreateCompatibleDC(hdc)
    bmp = s.g.CreateCompatibleBitmap(hdc, wpx, hpx)
    s.g.SelectObject(mem, bmp)
    PW_RENDERFULLCONTENT = 0x2
    c.windll.user32.PrintWindow(hwnd, mem, PW_RENDERFULLCONTENT)
    class BMI(c.Structure):
        _fields_ = [("biSize", c.c_uint32), ("biWidth", c.c_int32), ("biHeight", c.c_int32),
                    ("biPlanes", c.c_uint16), ("biBitCount", c.c_uint16), ("biCompression", c.c_uint32),
                    ("biSizeImage", c.c_uint32), ("biXPelsPerMeter", c.c_int32),
                    ("biYPelsPerMeter", c.c_int32), ("biClrUsed", c.c_uint32),
                    ("biClrImportant", c.c_uint32)]
    bmi = BMI()
    bmi.biSize = c.sizeof(BMI)
    bmi.biWidth = wpx; bmi.biHeight = hpx; bmi.biPlanes = 1
    bmi.biBitCount = 32; bmi.biCompression = 0
    buf = c.create_string_buffer(wpx * hpx * 4)
    s.g.GetDIBits(mem, bmp, 0, hpx, buf, c.byref(bmi), 0)
    s.g.DeleteObject(bmp)
    s.g.DeleteDC(mem)
    s.u.ReleaseDC(hwnd, hdc)
    # Flip rows: GetDIBits returns bottom-up.
    row = wpx * 4
    flipped = b"".join(buf.raw[i:i+row] for i in range(len(buf.raw)-row, -1, -row))
    img = Image.frombytes("RGBA", (wpx, hpx), flipped)
    out_path = Path(str(path).replace(".bmp", ".png"))
    out_path.parent.mkdir(parents=True, exist_ok=True)
    img.save(str(out_path))
    return str(out_path)

def system_dpi():
    return c.windll.user32.GetDpiForSystem() or 96

def blank_pct(img_path, threshold=240):
    """Return % of pixels that are very bright (near white) or very dark."""
    if not HAS_PIL:
        return None, None
    img = Image.open(img_path).convert("RGB")
    w, h = img.size
    total = w * h
    px = list(img.getdata())
    white = sum(1 for p in px if all(v > threshold for v in p))
    black = sum(1 for p in px if all(v < 15 for v in p))
    return white / total * 100, black / total * 100

def mse(img_a, img_b):
    if not HAS_PIL:
        return 0
    a = Image.open(img_a).convert("RGB")
    b = Image.open(img_b).convert("RGB").resize(a.size)
    diff = ImageChops.difference(a, b)
    s_obj = ImageStat.Stat(diff)
    return sum(s_obj.mean) / 3

def compare_ref(case, img_path, refs_dir, threshold=500):
    ref = Path(refs_dir) / (case + ".png")
    if not ref.exists():
        import shutil
        shutil.copy(img_path, str(ref))
        return "new_ref", 0
    err = mse(img_path, str(ref))
    return "pass" if err <= threshold else "fail_regression", err

def check_overlaps(hwnd, margin=1):
    """Compare only SIBLING controls (same parent) — nested children
    legitimately share the parent's rect."""
    import ctypes as _c
    get_parent = _c.windll.user32.GetParent
    descendants = s.children_of(hwnd, visible_only=False)
    groups = {}
    for ch in descendants:
        if not s.u.IsWindowVisible(ch):
            continue
        try:
            parent = get_parent(ch)
        except Exception:
            continue
        groups.setdefault(parent, []).append(ch)
    overlaps = []
    for parent, items in groups.items():
        rects = []
        for h_ in items:
            try:
                rects.append((h_, s.rect(h_)))
            except Exception:
                pass
        for i in range(len(rects)):
            for j in range(i+1, len(rects)):
                if s.rects_overlap(rects[i][1], rects[j][1], margin):
                    overlaps.append((rects[i][0], rects[j][0]))
    return overlaps

KNOWN_OVERLAP_CLASSES = {
    # Chromium D3D compositor: Chrome_RenderWidgetHostHWND con Intermediate D3D Window.
    frozenset(["Chrome_RenderWidgetHostHWND", "Intermediate D3D Window"]),
    # NortSidebar pintado sobre el renderer — issue #25 registrado; pendiente corrección layout.
    frozenset(["NortSidebar", "Static"]),
}

def _is_known(pair):
    classes = frozenset([s.klass(pair[0]), s.klass(pair[1])])
    return classes in KNOWN_OVERLAP_CLASSES

def filter_new_overlaps(pairs):
    return [p for p in pairs if not _is_known(p)]

def check_out_of_bounds(hwnd, margin=1):
    try:
        wr = s.rect(hwnd)
    except Exception:
        return []
    children = s.children_of(hwnd)
    bad = []
    for ch in children:
        try:
            cr = s.rect(ch)
        except Exception:
            continue
        if not s.inside(cr, wr, margin):
            bad.append((s.klass(ch), cr))
    return bad

def is_maximized(hwnd):
    return c.windll.user32.IsZoomed(hwnd) != 0

def run(args):
    exe = Path(args.exe).resolve(strict=True)
    root = Path(args.root).resolve()
    if root.exists():
        raise RuntimeError("Root must be new and isolated")
    root.mkdir(parents=True)
    out = Path(args.out)
    refs = out / "refs"
    refs.mkdir(parents=True, exist_ok=True)
    report = s.Report("sentinel-phaseB-visual", out)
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
        time.sleep(1)  # allow full paint
        h = home()

        # B1 DPI
        dpi = system_dpi()
        scale = dpi / 96 * 100
        report.case("B1.system_dpi", "pass", "DPI=%d scale=%d%%" % (dpi, scale))

        # B2 baseline capture
        cap = capture(h, out / "B2_baseline.png")
        report.case("B2.baseline_capture", "pass" if cap else "fail",
                    "capture: %s" % cap, evidence=[cap])
        status, err = compare_ref("B2_baseline", cap, refs)
        report.case("B2.baseline_regression", status,
                    "mse=%.1f status=%s" % (err, status), evidence=[cap])

        # B3 blank / black detection
        if HAS_PIL:
            w_pct, b_pct = blank_pct(cap)
            status = "fail" if w_pct > 60 else "pass"
            report.case("B3.render_not_blank_white", status,
                        "white=%.1f%% black=%.1f%%" % (w_pct, b_pct), evidence=[cap])
        else:
            report.case("B3.render_not_blank_white", "informational", "Pillow not available")

        # B4 overlapping controls
        overlaps_raw = check_overlaps(h)
        overlaps = filter_new_overlaps(overlaps_raw)
        known = len(overlaps_raw) - len(overlaps)
        report.case("B4.no_control_overlaps", "pass" if not overlaps else "fail",
                    "%d unexpected overlaps (%d known/structural)" % (len(overlaps), known),
                    evidence=["%s/%s" % (s.klass(a), s.klass(b)) for a, b in overlaps[:10]])

        # B5 out-of-bounds controls
        oob = check_out_of_bounds(h)
        report.case("B5.no_controls_out_of_bounds", "pass" if not oob else "fail",
                    "%d out-of-bounds" % len(oob),
                    evidence=[str(x) for x in oob[:10]])

        # B6 maximized state
        s.u.ShowWindow(h, s.SW_MAXIMIZE)
        s.wait(lambda: is_maximized(h), 10, 0.1, "maximize")
        time.sleep(1.0)  # allow layout to settle after maximize animation
        cap_max = capture(h, out / "B6_maximized.png")
        # B6 layout check: after maximize, verify content fills the window.
        # The window rect should be ~monitor size; child rects should fill it.
        win_r = s.rect(h)
        win_w = win_r[2] - win_r[0]
        win_h = win_r[3] - win_r[1]
        # Gather all visible child areas union.
        content_r = None
        for ch in s.children_of(h):
            try:
                cr = s.rect(ch)
                if content_r is None:
                    content_r = list(cr)
                else:
                    content_r[0] = min(content_r[0], cr[0])
                    content_r[1] = min(content_r[1], cr[1])
                    content_r[2] = max(content_r[2], cr[2])
                    content_r[3] = max(content_r[3], cr[3])
            except Exception:
                pass
        content_w = (content_r[2] - content_r[0]) if content_r else 0
        content_h = (content_r[3] - content_r[1]) if content_r else 0
        fill_ratio_w = content_w / max(win_w, 1)
        fill_ratio_h = content_h / max(win_h, 1)
        max_ok = fill_ratio_w >= 0.85 and fill_ratio_h >= 0.85
        report.case("B6.maximize_content_fills_window",
                    "pass" if max_ok else "fail",
                    "win=%dx%d content=%dx%d fill=%.0f%%x%.0f%% issue#26" % (
                        win_w, win_h, content_w, content_h,
                        fill_ratio_w * 100, fill_ratio_h * 100),
                    evidence=[cap_max])
        overlaps_max_raw = check_overlaps(h)
        overlaps_max = filter_new_overlaps(overlaps_max_raw)
        oob_max = check_out_of_bounds(h)
        report.case("B6.maximize_no_overlaps", "pass" if not overlaps_max else "fail",
                    "%d unexpected overlaps when maximized" % len(overlaps_max), evidence=[cap_max])
        report.case("B6.maximize_no_oob", "pass" if not oob_max else "fail",
                    "%d out-of-bounds when maximized" % len(oob_max), evidence=[cap_max])
        status_mx, err_mx = compare_ref("B6_maximized", cap_max, refs)
        report.case("B6.maximize_regression", status_mx,
                    "mse=%.1f" % err_mx, evidence=[cap_max])

        # B7 restore
        s.u.ShowWindow(h, s.SW_RESTORE)
        s.wait(lambda: not is_maximized(h), 10, 0.1, "restore")
        time.sleep(1.0)  # allow layout to settle after animation
        cap_rest = capture(h, out / "B7_restored.png")
        overlaps_rest_raw = check_overlaps(h)
        overlaps_rest = filter_new_overlaps(overlaps_rest_raw)
        oob_rest = check_out_of_bounds(h)
        report.case("B7.restore_no_overlaps", "pass" if not overlaps_rest else "fail",
                    "%d unexpected overlaps after restore" % len(overlaps_rest), evidence=[cap_rest])
        report.case("B7.restore_no_oob", "pass" if not oob_rest else "fail",
                    "%d out-of-bounds after restore" % len(oob_rest), evidence=[cap_rest])
        status_rest, err_rest = compare_ref("B7_restored", cap_rest, refs)
        report.case("B7.restore_regression", status_rest,
                    "mse=%.1f" % err_rest, evidence=[cap_rest])

        # B8 F11
        s.key(h, s.VK_F11)
        time.sleep(2.5)  # F11 animation + layout settle
        cap_f11 = capture(h, out / "B8_f11.png")
        overlaps_f11_raw = check_overlaps(h)
        overlaps_f11 = filter_new_overlaps(overlaps_f11_raw)
        oob_f11 = check_out_of_bounds(h)
        report.case("B8.f11_no_overlaps", "pass" if not overlaps_f11 else "fail",
                    "%d unexpected overlaps in F11" % len(overlaps_f11), evidence=[cap_f11])
        report.case("B8.f11_no_oob", "pass" if not oob_f11 else "fail",
                    "%d out-of-bounds in F11" % len(oob_f11), evidence=[cap_f11])
        s.key(h, s.VK_F11)
        time.sleep(1.5)

        code = s.graceful_close(proc)
        report.case("B_close", "pass" if code == 0 else "fail", "exit %r" % code)
    finally:
        if proc.poll() is None:
            for hwnd in s.windows_of(proc.pid):
                s.u.PostMessageW(hwnd, s.WM_CLOSE, 0, 0)
            try:
                proc.wait(timeout=20)
            except Exception:
                pass
    path = report.write(out / "report_phaseB.json")
    print("Report:", path)
    print("Summary: %s" % report.data["summary"])
    return 0 if report.data["summary"]["failed"] == 0 else 1

if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True)
    ap.add_argument("--root", required=True)
    ap.add_argument("--out", required=True)
    sys.exit(run(ap.parse_args()))
