//! Memory strategy experiments with measured (not assumed) outcomes.
//!
//! Each experiment:
//! 1. snapshots the global counters and resets the peak watermark,
//! 2. runs both strategies being compared,
//! 3. returns metrics + the hypothesis being tested + honest notes about
//!    what the counters can and cannot show.
//!
//! Timing metrics are reported for context; allocation counts are the
//! headline (deterministic), wall time is not asserted in tests.

use crate::counting::{self, bytes_to_mib};
use serde::{Deserialize, Serialize};
use std::hint::black_box;
use std::io::Write;
use std::time::Instant;

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Metric {
    pub key: String,
    pub value: f64,
    pub unit: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct ExperimentResult {
    pub name: String,
    /// The claim under test. Marked as hypothesis when the expected value
    /// is not proven by the measurement itself.
    pub hypothesis: String,
    pub measured: Vec<Metric>,
    pub notes: Vec<String>,
}

impl ExperimentResult {
    pub fn metric(&self, key: &str) -> Option<f64> {
        self.measured.iter().find(|m| m.key == key).map(|m| m.value)
    }
}

fn m(key: &str, value: f64, unit: &str) -> Metric {
    Metric {
        key: key.to_string(),
        value,
        unit: unit.to_string(),
    }
}

struct Window {
    start: counting::Counters,
    t0: Instant,
}

/// Snapshots counters, resets the peak watermark and starts the clock.
fn begin() -> Window {
    let start = counting::snapshot();
    counting::reset_peak();
    Window {
        start,
        t0: Instant::now(),
    }
}

impl Window {
    /// Ends the window: returns `(delta, peak_above_start, elapsed_ms)`.
    fn end(self) -> (counting::CounterDelta, u64, f64) {
        let after = counting::snapshot();
        let d = counting::delta(&self.start, &after);
        let peak = after.peak_live_bytes.saturating_sub(self.start.live_bytes);
        let ms = self.t0.elapsed().as_secs_f64() * 1000.0;
        (d, peak, ms)
    }
}

const HARNESS_NOTE: &str =
    "counters include harness noise (timers, checksums); the measured work dwarfs it";

/// Vec growth strategy: `push` into an empty `Vec` vs pre-reserving.
pub fn vec_strategies(n: usize) -> ExperimentResult {
    let n = n.max(2);

    let w = begin();
    let mut grow: Vec<u64> = Vec::new();
    for i in 0..n as u64 {
        grow.push(i);
    }
    let (grow_d, _grow_peak, grow_ms) = w.end();
    black_box(grow[n - 1]);
    let grow_len = grow.len();
    drop(grow);

    let w = begin();
    let mut reserve: Vec<u64> = Vec::with_capacity(n);
    for i in 0..n as u64 {
        reserve.push(i);
    }
    let (reserve_d, _reserve_peak, reserve_ms) = w.end();
    black_box(reserve[n - 1]);
    let reserve_len = reserve.len();
    drop(reserve);

    ExperimentResult {
        name: "vec-grow-vs-reserve".to_string(),
        hypothesis: format!(
            "reserving capacity up-front turns ~log2({n}) reallocations into 1 allocation"
        ),
        measured: vec![
            m("n_elements", n as f64, "count"),
            m("grow_allocs", grow_d.allocs as f64, "allocs"),
            m("grow_mib", bytes_to_mib(grow_d.requested_bytes), "MiB"),
            m("grow_ms", grow_ms, "ms"),
            m("reserve_allocs", reserve_d.allocs as f64, "allocs"),
            m("reserve_mib", bytes_to_mib(reserve_d.requested_bytes), "MiB"),
            m("reserve_ms", reserve_ms, "ms"),
            m("grow_final_len", grow_len as f64, "count"),
            m("reserve_final_len", reserve_len as f64, "count"),
        ],
        notes: vec![
            HARNESS_NOTE.to_string(),
            "grow strategy requests ~(2n−1) u64 slots overall (doubling), reserve requests exactly n"
                .to_string(),
        ],
    }
}

/// Batch string building: one `String` per row vs a single arena buffer.
pub fn string_batch(n: usize) -> ExperimentResult {
    let n = n.max(2);

    let w = begin();
    let mut rows: Vec<String> = Vec::with_capacity(n);
    for i in 0..n {
        rows.push(format!("row-{i:08}"));
    }
    let (rows_d, _rows_peak, rows_ms) = w.end();
    black_box(rows.iter().map(String::len).sum::<usize>());
    drop(rows);

    let w = begin();
    let mut arena: Vec<u8> = Vec::with_capacity(n * 16);
    for i in 0..n {
        let _ = std::writeln!(&mut arena, "row-{i:08}");
    }
    let (arena_d, _arena_peak, arena_ms) = w.end();
    black_box(arena.len());
    drop(arena);

    ExperimentResult {
        name: "strings-per-row-vs-arena".to_string(),
        hypothesis: format!(
            "formatting {n} rows into one arena buffer needs ~1 allocation instead of {n}"
        ),
        measured: vec![
            m("rows", n as f64, "count"),
            m("string_allocs", rows_d.allocs as f64, "allocs"),
            m("string_mib", bytes_to_mib(rows_d.requested_bytes), "MiB"),
            m("string_ms", rows_ms, "ms"),
            m("arena_allocs", arena_d.allocs as f64, "allocs"),
            m("arena_mib", bytes_to_mib(arena_d.requested_bytes), "MiB"),
            m("arena_ms", arena_ms, "ms"),
        ],
        notes: vec![
            HARNESS_NOTE.to_string(),
            "both strategies pre-reserve their outer container, so the delta isolates per-row strings"
                .to_string(),
        ],
    }
}

/// Leak-registry workflow: detect a forgotten value, no false positives
/// from normal drops, clean reset.
pub fn leak_demo() -> ExperimentResult {
    crate::leak::reset();

    let forgotten = crate::leak::Tracked::new("memory-lab:demo-forgotten", vec![0u8; 4096]);
    let forgotten_id = forgotten.id();
    std::mem::forget(forgotten);
    let detected = crate::leak::leak_count();

    {
        let control = crate::leak::Tracked::new("memory-lab:control", 1u8);
        assert_eq!(control.get(), &1u8);
    }
    let after_normal_drop = crate::leak::leak_count();

    crate::leak::reset();
    let after_reset = crate::leak::leak_count();

    ExperimentResult {
        name: "leak-registry-demo".to_string(),
        hypothesis: "a forgotten Tracked value is reported; normal drops produce no false positives"
            .to_string(),
        measured: vec![
            m("detected_after_forget", detected as f64, "leaks"),
            m("after_normal_drop", after_normal_drop as f64, "leaks"),
            m("after_reset", after_reset as f64, "leaks"),
            m("forgotten_id", forgotten_id as f64, "address"),
            m("forgotten_bytes", 4096.0, "bytes"),
        ],
        notes: vec![
            "the registry only sees values wrapped in Tracked — it is a workflow prototype, not a heap profiler"
                .to_string(),
            "the demo intentionally leaks 4 KiB once (forgotten box); reset() clears labels, not memory"
                .to_string(),
        ],
    }
}

/// Allocation/free pattern: allocate N blocks, free every other one and
/// report how many bytes stay live (retention proxy).
pub fn retention_pattern(blocks: usize, block_bytes: usize) -> ExperimentResult {
    let blocks = blocks.max(4);
    let block_bytes = block_bytes.max(64);

    let baseline = counting::snapshot().live_bytes;
    let w = begin();
    let all: Vec<Box<[u8]>> = (0..blocks)
        .map(|_| vec![0xAAu8; block_bytes].into_boxed_slice())
        .collect();
    let (alloc_d, peak, alloc_ms) = w.end();
    black_box(all[0][0]);

    let t0 = Instant::now();
    let mut kept: Vec<Box<[u8]>> = Vec::with_capacity(blocks / 2 + 1);
    for (i, block) in all.into_iter().enumerate() {
        if i % 2 == 1 {
            kept.push(block);
        }
        // even indices fall out of scope here and are freed
    }
    let free_ms = t0.elapsed().as_secs_f64() * 1000.0;
    let retained_bytes = counting::snapshot().live_bytes.saturating_sub(baseline);
    let expected = (blocks / 2 * block_bytes) as f64;
    black_box(kept.len());
    drop(kept);

    ExperimentResult {
        name: "free-pattern-retention".to_string(),
        hypothesis: format!(
            "freeing every other one of {blocks} × {block_bytes} B blocks leaves ~half the bytes live"
        ),
        measured: vec![
            m("blocks", blocks as f64, "count"),
            m("block_bytes", block_bytes as f64, "bytes"),
            m("alloc_allocs", alloc_d.allocs as f64, "allocs"),
            m("alloc_mib", bytes_to_mib(alloc_d.requested_bytes), "MiB"),
            m("alloc_ms", alloc_ms, "ms"),
            m("peak_mib", bytes_to_mib(peak), "MiB"),
            m("retained_mib", bytes_to_mib(retained_bytes), "MiB"),
            m(
                "retained_ratio",
                if expected > 0.0 {
                    retained_bytes as f64 / expected
                } else {
                    0.0
                },
                "ratio",
            ),
            m("free_ms", free_ms, "ms"),
        ],
        notes: vec![
            HARNESS_NOTE.to_string(),
            "retained_bytes is measured against the live counter at experiment start, so harness \
             allocations are included; ratio ≈ 1.0 means half the blocks stayed live as expected"
                .to_string(),
            "this is a retention proxy: the counters cannot observe external fragmentation or \
             allocator rounding — true fragmentation needs heap introspection (not built here)"
                .to_string(),
        ],
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn metric_lookup_and_presence() {
        let r = vec_strategies(1_024);
        assert!(r.metric("grow_allocs").is_some());
        assert!(r.metric("reserve_allocs").is_some());
        assert!(r.metric("nope").is_none());
        assert!(!r.hypothesis.is_empty());
    }

    #[test]
    fn tiny_sizes_are_clamped() {
        for r in [vec_strategies(0), string_batch(1), retention_pattern(1, 1)] {
            assert!(!r.measured.is_empty(), "{} produced metrics", r.name);
            for metric in &r.measured {
                assert!(
                    metric.value.is_finite(),
                    "{}.{} not finite",
                    r.name,
                    metric.key
                );
            }
        }
    }
}
