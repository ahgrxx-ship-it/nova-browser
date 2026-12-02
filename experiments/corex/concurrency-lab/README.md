# NORT CoreX Concurrency Lab

Standalone experiment crate (M020) that **measures** synchronization
behavior and *demonstrates* races/deadlocks deterministically. Never
linked into the NORT browser. All code is safe Rust.

## What it contains

- **`atomics`** — `counter-mutex-vs-atomic`: N threads × M increments
  through `Mutex<u64>` vs `AtomicU64::fetch_add(Relaxed)`. Correctness
  anchor: both totals must equal N×M; only then is wall time meaningful.
- **`channels`** — `channel-bounded-vs-unbounded`: `sync_channel(8)` vs
  `channel()` over 4 KiB messages, reporting throughput **and a sampled
  peak in-flight** (the producer samples `sent − received` after every
  send), so back-pressure is observed rather than assumed.
- **`litmus`** — two deterministic demonstrations:
  - `lost-update-check-then-act`: a Mutex released between read and write
    loses exactly one increment per round (a `Barrier` forces both stale
    reads); `fetch_add` control never loses one.
  - `deadlock-opposite-lock-order`: opposite order blocks both threads,
    same order proceeds. The second acquisition uses `try_lock` against a
    deadline, so the suite **observes** the deadlock and unwinds instead
    of hanging.
- **`lockorder`** — `lock-order-cycle-detector`: a `lockdep`-style graph
  that records `held → wanted` edges and refuses any acquisition that
  would close a cycle (including re-acquiring a held lock). This is the
  counterpart to the deadlock litmus: that one hangs-and-observes, this
  one refuses-before.

## Usage

```powershell
cargo run --release --manifest-path experiments/corex/concurrency-lab/Cargo.toml -- --json report.json
cargo run --release --manifest-path experiments/corex/concurrency-lab/Cargo.toml -- --quick
```

- Wall time is **context only** (turbo/thermals/other load are not
  controlled); tests assert correctness anchors and *shapes*, never
  timing orderings.
- Every experiment prints its hypothesis, its measured metrics and a
  verdict computed from those numbers.

## Design note: the harness must not deadlock itself

The same-order deadlock control rendezvouses **before** locking (both
threads would otherwise collide on lock A *and* on the barrier). The
opposite-order case rendezvouses *after* locking its distinct first lock.
Getting this shape wrong hangs the test suite — it is documented in
`litmus.rs` and asserted by a test with a wall-clock ceiling.

## Evidence

`docs/corex/evidence/concurrency-lab-report.json` (schema
`corex-concurrency-lab/1`).

## Tests

```powershell
cargo test --manifest-path experiments/corex/concurrency-lab/Cargo.toml
```

Integration tests run the real threads and assert: exact counter totals,
the deterministic lost-update count (40 of 80), the deadlock shape
(2/2 same-order success, 0/2 opposite-order), the tracker accepting a
consistent order while refusing all three cycle shapes, and a JSON
round-trip.
