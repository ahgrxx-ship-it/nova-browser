# NORT CoreX Memory Lab

Standalone experiment crate (M020) that **measures** allocation behavior
instead of assuming it. Never linked into the NORT browser.

## What it contains

- **`counting`** — a `#[global_allocator]` wrapper around the system
  allocator with relaxed-atomic counters: allocations, requested bytes,
  live bytes, peak watermark, failures. No allocation happens inside the
  counter, so it cannot recurse.
- **`leak`** — a label registry (`Tracked<T>`): values that are forgotten
  (`mem::forget`, lost thread) stay listed; normally dropped values leave
  no trace. A workflow prototype, not a heap profiler — it only sees what
  the developer wraps.
- **`experiments`** — four measured comparisons:
  1. `vec-grow-vs-reserve` — `push` into an empty `Vec` vs
     `with_capacity` (allocation count, requested MiB, wall time);
  2. `strings-per-row-vs-arena` — one `String` per row vs one arena
     buffer written in place;
  3. `leak-registry-demo` — forgotten vs dropped values, false-positive
     check, reset;
  4. `free-pattern-retention` — allocate N blocks, free every other one,
     measure retained bytes (a *retention proxy*: the counters cannot see
     external fragmentation — stated in the notes).

## Usage

```powershell
cargo run --release --manifest-path experiments/corex/memory-lab/Cargo.toml -- --json report.json
cargo run --release --manifest-path experiments/corex/memory-lab/Cargo.toml -- --quick
```

- Allocation counts are deterministic and are what tests assert; wall time
  is reported as context only (turbo/thermals are not controlled).
- Every experiment prints its hypothesis and its notes, including harness
  noise and what the counters cannot show.

## Evidence

`docs/corex/evidence/memory-lab-report.json` (schema
`corex-memory-lab/1`).

## Tests

```powershell
cargo test --manifest-path experiments/corex/memory-lab/Cargo.toml
```

The integration tests install the counting allocator in the test binary
and assert the claims by measurement (reserve < grow, arena ≪ per-row,
leak detected / no false positives, retention ≈ half).
