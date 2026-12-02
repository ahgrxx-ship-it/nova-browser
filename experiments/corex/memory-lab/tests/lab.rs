//! Integration tests running the experiments against the *real* process
//! allocator (this test binary installs `CountingAllocator`), so the
//! allocation claims are validated by measurement, not by inspection.

use corex_memory_lab::counting::CountingAllocator;
use corex_memory_lab::experiments::{self, ExperimentResult};
use std::sync::{Mutex, MutexGuard};

#[global_allocator]
static GLOBAL: CountingAllocator = CountingAllocator;

/// The counters are process-global, but `cargo test` runs tests in
/// parallel threads: without this lock, one test's allocations land inside
/// another test's measurement window (observed: reserve showed 12 allocs,
/// retention ratio 1.54). Every test that *measures* holds this lock.
static MEASURE_LOCK: Mutex<()> = Mutex::new(());

fn measured() -> MutexGuard<'static, ()> {
    MEASURE_LOCK
        .lock()
        .unwrap_or_else(|poisoned| poisoned.into_inner())
}

fn metric(r: &ExperimentResult, key: &str) -> f64 {
    r.metric(key)
        .unwrap_or_else(|| panic!("{} missing metric {key}", r.name))
}

#[test]
fn reserve_allocates_less_than_grow() {
    let _guard = measured();
    let r = experiments::vec_strategies(100_000);
    let grow = metric(&r, "grow_allocs");
    let reserve = metric(&r, "reserve_allocs");
    // Growth must realloc repeatedly; reserve must need (almost) exactly one.
    assert!(
        reserve < grow,
        "reserve ({reserve}) must beat grow ({grow})"
    );
    assert!(
        reserve <= 3.0,
        "reserve should be a single allocation (slack for harness noise), got {reserve}"
    );
    assert!(
        grow >= 10.0,
        "doubling 100k elements must realloc many times, got {grow}"
    );
    // Same result either way.
    assert_eq!(metric(&r, "grow_final_len"), 100_000.0);
    assert_eq!(metric(&r, "reserve_final_len"), 100_000.0);
}

#[test]
fn arena_uses_far_fewer_allocations_than_per_row_strings() {
    let _guard = measured();
    let r = experiments::string_batch(5_000);
    let per_row = metric(&r, "string_allocs");
    let arena = metric(&r, "arena_allocs");
    assert!(
        per_row >= 5_000.0,
        "one String per row means ≥1 alloc each, got {per_row}"
    );
    assert!(
        arena < per_row / 10.0,
        "arena ({arena}) must be far below per-row ({per_row})"
    );
}

#[test]
fn leak_registry_reports_forgotten_and_ignores_drops() {
    let _guard = measured();
    let r = experiments::leak_demo();
    assert_eq!(metric(&r, "detected_after_forget"), 1.0);
    // The control box dropped normally must not appear.
    assert_eq!(metric(&r, "after_normal_drop"), 1.0);
    assert_eq!(metric(&r, "after_reset"), 0.0);
}

#[test]
fn freeing_every_other_block_leaves_about_half_live() {
    let _guard = measured();
    let r = experiments::retention_pattern(1_024, 4_096);
    let ratio = metric(&r, "retained_ratio");
    // Half the 4 MiB should stay; allow 15% slack for harness noise and
    // allocator bookkeeping observed in the counters.
    assert!(
        (0.85..=1.15).contains(&ratio),
        "retained ratio {ratio} outside 0.85..=1.15"
    );
    assert!(metric(&r, "peak_mib") >= metric(&r, "retained_mib"));
}

#[test]
fn counters_never_report_failed_allocations_in_these_experiments() {
    let _guard = measured();
    experiments::vec_strategies(1_000);
    experiments::string_batch(100);
    let snap = corex_memory_lab::counting::snapshot();
    assert_eq!(snap.failed, 0, "no experiment should exhaust memory");
}
