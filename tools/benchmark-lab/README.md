# NORT CoreX Benchmark Lab

Reproducible micro-benchmark engine for the Project CORE-X laboratory
(M020). Standalone binary — never linked into the NORT browser.

## Build

```powershell
cargo build --release --manifest-path tools/benchmark-lab/Cargo.toml
```

## Usage

```text
corex-benchmark-lab run [--scenario <name>]... [--replicas N] [--target-ms N]
                        [--warmup N] [--quick] [--json out.json] [--csv out.csv]
corex-benchmark-lab compare <before.json> <after.json> [--json cmp.json]
corex-benchmark-lab list
```

### Built-in scenarios

| scenario | what one iteration does |
|---|---|
| `alloc-free-4k` | allocate, fill and drop a 4 KiB `Vec` |
| `memcpy-1m` | copy a 1 MiB buffer |
| `hash-strings` | SipHash 64 short strings (std hasher) |
| `json-roundtrip` | parse + re-serialize a ~2 KiB document |
| `sort-10k` | LCG shuffle + `sort_unstable` of 10,000 `u64` |
| `utf8-validate-64k` | UTF-8 validate a 64 KiB multilingual buffer |
| `parse-floats-1k` | parse 1,000 decimal strings to `f64` |

All scenarios are deterministic (seeded LCG, fixed inputs), CPU/memory
only — no I/O, no network, no sleeping, no security-relevant behavior.

## Measurement protocol

1. **Calibrate** — double iterations until a batch is long enough, then
   extrapolate so each timed batch lasts `--target-ms` (default 200 ms).
2. **Warmup** — `--warmup` untimed batches (default 3).
3. **Replicate** — `--replicas` timed batches (default 15); each yields one
   `ns/iter` sample. The *replica* is the unit of analysis, not the
   iteration: iterations inside a batch are correlated.
4. **Report** — median (headline), min/max, p95, mean, stddev, CV% and MAD.

## Reading results honestly

- **Median over mean** — one slow replica must not move the headline.
- **CV% / `⚠ unstable`** — CV > 5% means the run was noisy; increase
  replicas or quiet the machine.
- **`compare` is noise-aware** — a verdict only fires when |delta| exceeds
  `max(2%, max CV of both runs)`; otherwise it honestly says *no change*.
- **Systematic-shift warning** — if nearly all scenarios move in the same
  direction, the comparator flags it as machine-state (cold caches, first
  run of a fresh binary, CPU ramp, thermals), not as real changes. This was
  observed live on 2026-12-01: two consecutive identical runs showed −4%
  to −11% on all 7 scenarios. For real A/B comparisons: warm the machine,
  interleave runs (A/B/A/B), and compare medians.

## Evidence

Reports written by mission runs live in
`docs/corex/evidence/benchmark-lab-*.{json,csv,txt}`.

## Tests

```powershell
cargo test --manifest-path tools/benchmark-lab/Cargo.toml
```

28 tests: statistics on known data, calibration bounds, determinism of
every scenario, noise-aware verdicts, systematic-shift detection,
JSON/CSV round-trips and CLI parsing.
