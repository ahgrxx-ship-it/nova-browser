"""Regression (BASELINE-VALIDITY-01): benchmark_tree.py must reject a
launcher-only / zero-work start explicitly instead of reporting a misleading
CPU number. Isolated: uses a throwaway dummy launcher and temp dirs only.
No personal profile, no real browsing data.
"""
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
BENCH = HERE / "benchmark_tree.py"


def _dummy_launcher(dir_: Path) -> Path:
    """A launcher that exits immediately: no window, no renderer, no work."""
    bat = dir_ / "dummy-launcher.bat"
    bat.write_text("@echo off\r\nexit /b 0\r\n", encoding="utf-8")
    return bat


def test_launcher_only_is_rejected_explicitly():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp) / "bench"
        dummy = _dummy_launcher(Path(tmp))
        proc = subprocess.run(
            [sys.executable, str(BENCH), "--exe", str(dummy), "--kind", "nort",
             "--root", str(root), "--tabs", "5", "--repeats", "1"],
            capture_output=True, text=True, timeout=120)
        out = (proc.stdout or "") + (proc.stderr or "")
        assert proc.returncode != 0, "launcher-only run must fail, not succeed"
        # Must fail explicitly; never emit a cpu_one_core_percent sample.
        assert "cpu_one_core_percent" not in out, "no CPU sample from zero-work start"
        assert ("Bootstrap failed" in out or "did not become usable" in out
                or "No renderer" in out or "timeout" in out.lower()), out


if __name__ == "__main__":
    test_launcher_only_is_rejected_explicitly()
    print("ok")