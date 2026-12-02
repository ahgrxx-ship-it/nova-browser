//! Integration tests: every claim is validated by running the real
//! threads, not by reading the implementation.

use corex_concurrency_lab::report::{self, build_report, read_json};
use corex_concurrency_lab::{atomics, channels, litmus, lockorder};

/// All five experiments produce finite metrics and a non-empty verdict.
#[test]
fn every_experiment_reports_metrics_and_verdict() {
    let results = vec![
        atomics::counter_strategies(2, 20_000),
        channels::channel_strategies(2_000),
        litmus::lost_update(20),
        litmus::deadlock(80),
        lockorder::lock_order_demo(),
    ];
    for r in &results {
        assert!(!r.measured.is_empty(), "{} has no metrics", r.name);
        assert!(!r.verdict.is_empty(), "{} has no verdict", r.name);
        assert!(!r.hypothesis.is_empty(), "{} has no hypothesis", r.name);
        for m in &r.measured {
            assert!(m.value.is_finite(), "{}.{} not finite", r.name, m.key);
        }
        assert!(
            !r.verdict.contains("FALLO DE CORRECTITUD"),
            "{} correctness anchor failed: {}",
            r.name,
            r.verdict
        );
    }
}

/// The counter strategies must both reach the exact total — the anchor
/// that makes their timing comparable at all.
#[test]
fn counter_totals_are_exact() {
    let r = atomics::counter_strategies(4, 25_000);
    let expected = 100_000.0;
    assert_eq!(r.metric("mutex_total"), Some(expected));
    assert_eq!(r.metric("atomic_total"), Some(expected));
    assert_eq!(r.metric("expected_total"), Some(expected));
}

/// The lost update is deterministic: barriers force both stale reads.
#[test]
fn lost_update_is_deterministic() {
    let r = litmus::lost_update(40);
    assert_eq!(r.metric("check_then_act_final"), Some(40.0));
    assert_eq!(r.metric("expected_total"), Some(80.0));
    assert_eq!(r.metric("check_then_act_lost"), Some(40.0));
    assert_eq!(r.metric("atomic_control_total"), Some(80.0));
}

/// Opposite lock order times out on both threads; same order succeeds on
/// both — and the whole thing must finish well under a few seconds.
#[test]
fn deadlock_shape_is_isolated_to_opposite_order() {
    let t0 = std::time::Instant::now();
    let r = litmus::deadlock(100);
    let elapsed = t0.elapsed();
    assert_eq!(r.metric("same_order_got_both"), Some(2.0));
    assert_eq!(r.metric("same_order_timed_out"), Some(0.0));
    assert_eq!(r.metric("opposite_order_got_both"), Some(0.0));
    assert_eq!(r.metric("opposite_order_timed_out"), Some(2.0));
    // Two runs (same + opposite) each bounded by the deadline; generous
    // ceiling to catch a hang without being flaky on a loaded machine.
    assert!(
        elapsed < std::time::Duration::from_secs(10),
        "deadlock demo took {elapsed:?} — it should self-unwind"
    );
}

/// The lock-order tracker accepts a consistent order and refuses cycles.
#[test]
fn lock_order_tracker_flags_only_cycles() {
    let r = lockorder::lock_order_demo();
    assert!(r.verdict.contains("detector correcto"), "{}", r.verdict);
    assert_eq!(r.metric("consistent_accepted"), Some(3.0));
    assert_eq!(r.metric("opposite_refused"), Some(1.0));
    assert_eq!(r.metric("loop_refused"), Some(2.0));
    assert_eq!(r.metric("self_edge_refused"), Some(1.0));
}

/// The report survives a JSON round-trip with the right schema.
#[test]
fn report_json_roundtrip() {
    let rep = build_report(
        vec!["integration".to_string()],
        vec![lockorder::lock_order_demo()],
    );
    let dir = std::env::temp_dir().join("corex-concurrency-lab-it");
    std::fs::create_dir_all(&dir).expect("temp dir");
    let path = dir.join("report.json");
    let path_str = path.to_string_lossy().to_string();
    report::write_json(&rep, &path_str).expect("write");
    let back = read_json(&path_str).expect("read");
    assert_eq!(back.schema, report::SCHEMA);
    assert_eq!(back.experiments.len(), 1);
    assert_eq!(back.experiments[0].name, "lock-order-cycle-detector");
    let _ = std::fs::remove_file(&path);
}
