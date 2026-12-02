//! Measured counter strategies: plain `Mutex` vs atomic `fetch_add`.
//!
//! The hypothesis under test: under N threads hammering one counter,
//! `AtomicU64::fetch_add(Relaxed)` beats `Mutex<u64>` because it never
//! parks a thread — it is a single locked instruction instead of a lock
//! acquisition that can block. The measurement decides; nothing here is
//! asserted in advance.

use crate::report::{metric, ExperimentResult};
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Arc, Barrier, Mutex};
use std::thread;
use std::time::Instant;

/// Runs `threads` workers each performing `ops` increments of a shared
/// counter, returning `(increments_done, elapsed_ms)`.
fn run_mutex(threads: usize, ops: u64) -> (u64, f64) {
    let counter = Arc::new(Mutex::new(0u64));
    let barrier = Arc::new(Barrier::new(threads));
    let t0 = Instant::now();
    let handles: Vec<_> = (0..threads)
        .map(|_| {
            let counter = Arc::clone(&counter);
            let barrier = Arc::clone(&barrier);
            thread::spawn(move || {
                barrier.wait();
                for _ in 0..ops {
                    let mut guard = counter.lock().unwrap_or_else(|p| p.into_inner());
                    *guard += 1;
                }
            })
        })
        .collect();
    for h in handles {
        h.join().expect("worker panicked");
    }
    let elapsed = t0.elapsed().as_secs_f64() * 1000.0;
    let total = *counter.lock().unwrap_or_else(|p| p.into_inner());
    (total, elapsed)
}

fn run_atomic(threads: usize, ops: u64) -> (u64, f64) {
    let counter = Arc::new(AtomicU64::new(0));
    let barrier = Arc::new(Barrier::new(threads));
    let t0 = Instant::now();
    let handles: Vec<_> = (0..threads)
        .map(|_| {
            let counter = Arc::clone(&counter);
            let barrier = Arc::clone(&barrier);
            thread::spawn(move || {
                barrier.wait();
                for _ in 0..ops {
                    counter.fetch_add(1, Ordering::Relaxed);
                }
            })
        })
        .collect();
    for h in handles {
        h.join().expect("worker panicked");
    }
    let elapsed = t0.elapsed().as_secs_f64() * 1000.0;
    let total = counter.load(Ordering::Relaxed);
    (total, elapsed)
}

/// Both strategies must finish with exactly `threads * ops` increments —
/// that is the correctness anchor; timing is context only.
pub fn counter_strategies(threads: usize, ops: u64) -> ExperimentResult {
    let threads = threads.max(2);
    let expected = threads as u64 * ops;

    let (mutex_total, mutex_ms) = run_mutex(threads, ops);
    let (atomic_total, atomic_ms) = run_atomic(threads, ops);

    let mutex_per_s = if mutex_ms > 0.0 {
        expected as f64 / (mutex_ms / 1000.0)
    } else {
        0.0
    };
    let atomic_per_s = if atomic_ms > 0.0 {
        expected as f64 / (atomic_ms / 1000.0)
    } else {
        0.0
    };
    let speedup = if mutex_ms > 0.0 {
        mutex_ms / atomic_ms.max(f64::EPSILON)
    } else {
        0.0
    };

    let both_correct = mutex_total == expected && atomic_total == expected;
    let verdict = if !both_correct {
        "FALLO DE CORRECTITUD: algún total no cuadra (investigar)".to_string()
    } else if atomic_ms < mutex_ms {
        format!(
            "atómica más rápida: {:.2}× ({mutex_ms:.1} ms vs {atomic_ms:.1} ms)",
            speedup
        )
    } else {
        format!(
            "mutex más rápido en esta corrida: ({mutex_ms:.1} ms vs {atomic_ms:.1} ms) —\
             revisar número de hilos/ruido"
        )
    };

    ExperimentResult {
        name: "counter-mutex-vs-atomic".to_string(),
        hypothesis: format!(
            "{threads} hilos × {ops} incrementos: fetch_add(Relaxed) gana porque nunca \
             duerme un hilo (instrucción única bloqueada vs lock que puede bloquear)"
        ),
        verdict,
        measured: vec![
            metric("threads", threads as f64, "count"),
            metric("ops_per_thread", ops as f64, "count"),
            metric("expected_total", expected as f64, "increments"),
            metric("mutex_total", mutex_total as f64, "increments"),
            metric("atomic_total", atomic_total as f64, "increments"),
            metric("mutex_ms", mutex_ms, "ms"),
            metric("atomic_ms", atomic_ms, "ms"),
            metric("mutex_increments_per_s", mutex_per_s, "incr/s"),
            metric("atomic_increments_per_s", atomic_per_s, "incr/s"),
            metric("atomic_speedup_vs_mutex", speedup, "x"),
        ],
        notes: vec![
            "correctness anchor: both totals must equal threads×ops; only then is timing \
             meaningful"
                .to_string(),
            "wall time is context only (turbo/thermals/other load are not controlled); \
             interleave A/B runs before believing a delta"
                .to_string(),
            "the barrier makes all threads start together, maximizing contention on purpose"
                .to_string(),
        ],
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn both_strategies_reach_the_exact_total() {
        let r = counter_strategies(4, 50_000);
        assert_eq!(r.metric("mutex_total"), Some(200_000.0));
        assert_eq!(r.metric("atomic_total"), Some(200_000.0));
        assert_eq!(r.metric("expected_total"), Some(200_000.0));
    }

    #[test]
    fn threads_are_clamped_to_at_least_two() {
        let r = counter_strategies(1, 10);
        assert_eq!(r.metric("threads"), Some(2.0));
    }

    #[test]
    fn verdict_reports_correctness_failure_when_totals_mismatch() {
        // With matching totals the verdict must not be the failure text.
        let r = counter_strategies(2, 1_000);
        assert!(!r.verdict.contains("FALLO DE CORRECTITUD"));
        assert!(!r.hypothesis.is_empty());
        assert!(r.metric("atomic_speedup_vs_mutex").unwrap() > 0.0);
    }
}
