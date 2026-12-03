"""M0071 GENESIS window probe.

Drives a real NORT window through the Win32 API and reports what the shell
actually did: windows created, tabs opened, the tab strip order and the CPU the
browser process spent. It only sends the same messages Windows sends, so it can
not be satisfied by logic that never ran.

usage: python genesis_window_probe.py [--exe PATH] [--seconds N] [--json OUT]
"""
from __future__ import annotations

import argparse
import ctypes
import json
import statistics
import subprocess
import sys
import time
from ctypes import wintypes

user32 = ctypes.WinDLL("user32", use_last_error=True)
kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)

WM_COMMAND = 0x0111
WM_KEYDOWN = 0x0100
WM_KEYUP = 0x0101
WM_CLOSE = 0x0010
WM_MOUSEMOVE = 0x0200
WM_LBUTTONDOWN = 0x0201
WM_LBUTTONUP = 0x0202
WM_MBUTTONUP = 0x0208
WM_LBUTTONDBLCLK = 0x0203
VK_CONTROL = 0x11
VK_MENU = 0x12
VK_N = 0x4E

user32.EnumChildWindows.argtypes = [wintypes.HWND, ctypes.WINFUNCTYPE(
    wintypes.BOOL, wintypes.HWND, wintypes.LPARAM), wintypes.LPARAM]
user32.GetClassNameW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
user32.SendMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
user32.SendMessageW.restype = ctypes.c_ssize_t
user32.PostMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
user32.GetWindowRect.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.RECT)]


def window_title(hwnd: int) -> str:
    length = user32.GetWindowTextLengthW(hwnd)
    buffer = ctypes.create_unicode_buffer(length + 1)
    user32.GetWindowTextW(hwnd, buffer, length + 1)
    return buffer.value


def shell_windows() -> list[int]:
    found: list[int] = []

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def visit(hwnd, _):
        name = ctypes.create_unicode_buffer(64)
        user32.GetClassNameW(hwnd, name, 64)
        if name.value == "NortShellWindow" and user32.IsWindowVisible(hwnd):
            found.append(hwnd)
        return True

    user32.EnumWindows(visit, 0)
    return found


def tab_strip(shell: int) -> int | None:
    strips: list[int] = []

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def visit(hwnd, _):
        name = ctypes.create_unicode_buffer(64)
        user32.GetClassNameW(hwnd, name, 64)
        if name.value == "SysTabControl32":
            strips.append(hwnd)
        return True

    user32.EnumChildWindows(shell, visit, 0)
    return strips[0] if strips else None


def tab_count(strip: int) -> int:
    return int(user32.SendMessageW(strip, 0x1304, 0, 0))  # TCM_GETITEMCOUNT


def tab_rect(strip: int, index: int) -> wintypes.RECT | None:
    rect = wintypes.RECT(0, 0, 0, 0)
    ok = user32.SendMessageW(strip, 0x130A, index, ctypes.cast(ctypes.byref(rect), ctypes.c_void_p).value)  # TCM_GETITEMRECT
    return rect if ok else None


def process_cpu(pid: int) -> float:
    class FILETIME(ctypes.Structure):
        _fields_ = [("low", wintypes.DWORD), ("high", wintypes.DWORD)]

    class PMC(ctypes.Structure):
        _fields_ = [("cb", wintypes.DWORD), ("PageFaultCount", wintypes.DWORD),
                    ("PeakWorkingSetSize", ctypes.c_size_t), ("WorkingSetSize", ctypes.c_size_t),
                    ("QuotaPeakPagedPoolUsage", ctypes.c_size_t),
                    ("QuotaPagedPoolUsage", ctypes.c_size_t),
                    ("QuotaPeakNonPagedPoolUsage", ctypes.c_size_t),
                    ("QuotaNonPagedPoolUsage", ctypes.c_size_t),
                    ("PagefileUsage", ctypes.c_size_t), ("PeakPagefileUsage", ctypes.c_size_t),
                    ("PrivateUsage", ctypes.c_size_t)]

    handle = kernel32.OpenProcess(0x0400 | 0x0010, False, pid)
    if not handle:
        return -1.0
    if not handle:
        return -1.0
    try:
        creation, exit_, kernel, user = FILETIME(), FILETIME(), FILETIME(), FILETIME()
        if not kernel32.GetProcessTimes(handle, ctypes.byref(creation), ctypes.byref(exit_),
                                        ctypes.byref(kernel), ctypes.byref(user)):
            return -1.0
        ticks = (kernel.high << 32 | kernel.low) + (user.high << 32 | user.low)
        return ticks / 1e7  # seconds of CPU
    finally:
        kernel32.CloseHandle(handle)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", default="NORT.exe")
    parser.add_argument("--seconds", type=float, default=6.0)
    parser.add_argument("--json", default="")
    args = parser.parse_args()

    report: dict = {"exe": args.exe, "steps": []}
    proc = subprocess.Popen([args.exe], cwd=".")
    try:
        deadline = time.time() + 25
        windows: list[int] = []
        while time.time() < deadline:
            windows = shell_windows()
            if windows:
                break
            time.sleep(0.25)
        report["windows_at_start"] = len(windows)
        if not windows:
            report["error"] = "no shell window appeared"
            return 1
        main_window = windows[0]
        strip = tab_strip(main_window)
        report["tab_strip"] = bool(strip)
        time.sleep(2.5)
        report["tabs_at_start"] = tab_count(strip) if strip else 0

        # 1. A second window through the same command authority. Ctrl+N goes
        # through a message hook that reads the real keyboard state, so the
        # probe holds Ctrl down while the key is posted and gives focus to the
        # window, exactly as the user does.
        user32.SetForegroundWindow(main_window)
        user32.SetFocus(main_window)
        time.sleep(0.5)
        user32.keybd_event(VK_CONTROL, 0, 0, 0)
        time.sleep(0.15)
        state = user32.GetKeyState(VK_CONTROL)
        report["ctrl_state"] = state
        user32.keybd_event(VK_N, 0, 0, 0)
        time.sleep(0.25)
        user32.keybd_event(VK_N, 0, 2, 0)
        user32.keybd_event(VK_CONTROL, 0, 2, 0)
        time.sleep(2.5)
        after_ctrl_n = shell_windows()
        report["steps"].append({"step": "ctrl+n", "windows": len(after_ctrl_n),
                                "titles": [window_title(w) for w in after_ctrl_n],
                                "tabs": [tab_count(tab_strip(w)) for w in after_ctrl_n
                                         if tab_strip(w)]})

        # 2. Drag the first tab onto the second: a reorder, never a new tab.
        if strip and tab_count(strip) >= 2:
            first = tab_rect(strip, 0)
            second = tab_rect(strip, 1)
            if first and second:
                start = ((first.left + first.right) // 2, (first.top + first.bottom) // 2)
                end = ((second.left + second.right) // 2, (second.top + second.bottom) // 2)
                point = (start[1] << 16) | (start[0] & 0xFFFF)
                user32.SendMessageW(strip, WM_LBUTTONDOWN, 1, point)
                for step in range(1, 7):
                    x = start[0] + (end[0] - start[0]) * step // 6
                    y = start[1] + (end[1] - start[1]) * step // 6
                    user32.SendMessageW(strip, WM_MOUSEMOVE, 1, (y << 16) | (x & 0xFFFF))
                user32.SendMessageW(strip, WM_LBUTTONUP, 0, (end[1] << 16) | (end[0] & 0xFFFF))
                time.sleep(0.8)
                report["steps"].append({"step": "drag tab", "tabs": tab_count(strip)})

        # 3. Middle click closes exactly one tab.
        before = tab_count(strip) if strip else 0
        if strip and before >= 1:
            rect = tab_rect(strip, before - 1)
            if rect:
                point = (((rect.top + rect.bottom) // 2) << 16) | (((rect.left + rect.right) // 2) & 0xFFFF)
                user32.SendMessageW(strip, WM_MBUTTONUP, 0, point)
                time.sleep(1.5)
        report["steps"].append({"step": "middle click close", "before": before,
                                "after": tab_count(strip) if strip else 0})

        # 4. Idle CPU of the whole browser process over the sample window.
        samples = []
        for _ in range(6):
            samples.append(process_cpu(proc.pid))
            time.sleep(args.seconds / 6)
        deltas = [b - a for a, b in zip(samples, samples[1:])]
        report["idle_cpu_seconds_per_sample"] = round(statistics.median(deltas), 4)
        report["idle_cpu_percent_of_one_core"] = round(
            100.0 * statistics.median(deltas) / (args.seconds / 6), 2)
        report["windows_at_end"] = len(shell_windows())
    finally:
        for hwnd in shell_windows():
            user32.PostMessageW(hwnd, WM_CLOSE, 0, 0)
        try:
            proc.wait(timeout=12)
        except subprocess.TimeoutExpired:
            proc.kill()
    if args.json:
        with open(args.json, "w", encoding="utf-8") as handle:
            json.dump(report, handle, indent=2)
    print(json.dumps(report, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
