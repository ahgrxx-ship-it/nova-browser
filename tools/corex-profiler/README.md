# NORT CoreX Profiler

Standalone, low-overhead process diagnostics CLI for Windows. Part of the
Project CORE-X laboratory (M020). It is **not** linked into the NORT browser
and adds no monitoring to the commercial build.

## Build

```powershell
cargo build --release --manifest-path tools/corex-profiler/Cargo.toml
```

Toolchain: the repository `rust-toolchain.toml` (1.100.1). The binary links
through `windows-sys` raw-dylib imports, so no import libraries are required.

## Usage

```text
corex-profiler snapshot [--pid N] [--name S] [--tree] [--json out.json] [--csv out.csv] [--no-windows]
corex-profiler watch [--interval-ms N] [--duration-sec N] [--top N] [--json out.json] [--csv out.csv]
```

- **snapshot** — one full collection of every process: identity (PID +
  creation time + parent), threads, handles, GDI/USER objects, working set,
  private bytes, cumulative CPU times, cumulative I/O counters, visible and
  minimized window counts.
- **watch** — repeated sampling. Each sample is diffed against the previous
  observation of the *same* (PID, creation time) pair, producing interval CPU
  (%) and I/O (bytes/s) rates. CSV is flushed after every sample; Ctrl+C
  finishes cleanly and still writes the JSON report.

## Measurement conventions

- **CPU%** = `delta(kernel+user) / wall / logical_cpus * 100` — share of total
  system capacity (Task-Manager style). One fully busy core reads
  `100/ncpus` percent.
- **Recycled PIDs** are never merged: identity is `(pid, creation_time_100ns)`.
  A process observed mid-interval reports `null` rates instead of a spike that
  would include pre-interval work.
- **`null` means "not readable with available rights"**, never a fake zero.
- **Overhead is measurable**: every sample block carries `collect_ms`, and
  watch mode prints the profiler's own average CPU cost.

## Evidence safety

- Image paths have user profile roots redacted (`%USERPROFILE%`,
  `%LOCALAPPDATA%`, `%APPDATA%`) before leaving the collector — committed
  JSON/CSV can never leak the Windows account name.
- No hostname, no user names, no browsing data, no profile contents.

## Tests

```powershell
cargo test --manifest-path tools/corex-profiler/Cargo.toml
```

Unit tests cover CPU normalization, PID-reuse handling, tree attachment
rules, CSV escaping and report shape. `tests/live.rs` runs the real Win32
path against the current process (Windows only).

## Scope

This is a laboratory instrument: it runs on demand, exports JSON/CSV, and is
never registered as a service, scheduled task or background monitor.
