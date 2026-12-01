//! Deterministic race and deadlock demonstrations.
//!
//! Both litmus tests are **safe Rust** and reproduce on every run:
//!
//! 1. *Lost update* — a check-then-act split across a `Barrier` makes two
//!    threads read the same value and overwrite each other. The Mutex
//!    alone does not help because it is released between the read and the
//!    write. Control: `AtomicU64::fetch_add` in the same shape never
//!    loses an increment.
//! 2. *Deadlock* — two threads take the same two locks in opposite order.
//!    To avoid hanging the suite, the second acquisition uses `try_lock`
//!    against a deadline: "neither thread got the other's lock within
//!    `timeout_ms`" *is* the deadlock observation, and the test unwinds
//!    itself. Control: same acquisition order completes immediately.
//!
//! Note on the control: when both threads take A first they would collide
//! on A *and* on the barrier, so the same-order case waits at the start
//! barrier before locking anything, while the opposite-order case waits
//! after locking its distinct first lock. Getting this wrong deadlocks the
//! harness itself, which is why the shape is spelled out.

use crate::report::{metric, ExperimentResult};
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Arc, Barrier, Mutex};
use std::thread;
use std::time::{Duration, Instant};

/// Reads the counter through a Mutex, then writes `value + 1` after the
/// barrier — the classic check-then-act shape.
fn lost_update_final(rounds: usize) -> usize {
    let counter = Arc::new(Mutex::new(0u64));
    let start = Arc::new(Barrier::new(2));
    let wrote = Arc::new(Barrier::new(2));

    let handles: Vec<_> = (0..2)
        .map(|_| {
            let counter = Arc::clone(&counter);
            let start = Arc::clone(&start);
            let wrote = Arc::clone(&wrote);
            thread::spawn(move || {
                for _ in 0..rounds {
                    // Phase 1: both threads read the same snapshot.
                    let seen = {
                        let guard = counter.lock().unwrap_or_else(|p| p.into_inner());
                        *guard
                    };
                    start.wait();
                    // Phase 2: both write from that stale snapshot.
                    {
                        let mut guard = counter.lock().unwrap_or_else(|p| p.into_inner());
                        *guard = seen + 1;
                    }
                    wrote.wait();
                }
            })
        })
        .collect();
    for h in handles {
        h.join().expect("worker panicked");
    }
    // Bind first: a MutexGuard temporary in the tail expression would be
    // dropped after `counter`, outliving its borrow (E0597).
    let final_value = *counter.lock().unwrap_or_else(|p| p.into_inner());
    final_value as usize
}

/// Same shape with `fetch_add`: no stale snapshot exists to lose.
fn atomic_control_total(rounds: usize) -> usize {
    let counter = Arc::new(AtomicU64::new(0));
    let barrier = Arc::new(Barrier::new(2));
    let handles: Vec<_> = (0..2)
        .map(|_| {
            let counter = Arc::clone(&counter);
            let barrier = Arc::clone(&barrier);
            thread::spawn(move || {
                for _ in 0..rounds {
                    barrier.wait();
                    counter.fetch_add(1, Ordering::Relaxed);
                }
            })
        })
        .collect();
    for h in handles {
        h.join().expect("worker panicked");
    }
    counter.load(Ordering::Relaxed) as usize
}

pub fn lost_update(rounds: usize) -> ExperimentResult {
    let rounds = rounds.max(10);
    let expected = rounds * 2;

    let final_value = lost_update_final(rounds);
    let atomic_total = atomic_control_total(rounds);
    let lost = expected.saturating_sub(final_value);

    let verdict = if final_value < expected && atomic_total == expected {
        format!(
            "carrera DEMOSTRADA: check-then-act perdió {lost} de {expected} incrementos \
             (final {final_value}) mientras fetch_add llegó a {atomic_total}"
        )
    } else if final_value >= expected && atomic_total == expected {
        "no reproducido en esta corrida — revisar (el barrier debería forzarlo)".to_string()
    } else {
        format!("control atómico inesperado: {atomic_total} ≠ {expected} (investigar)")
    };

    ExperimentResult {
        name: "lost-update-check-then-act".to_string(),
        hypothesis: format!(
            "2 hilos × {rounds} rondas con lectura y escritura separadas por Barrier: \
             el Mutex no evita la pérdida (se libera entre leer y escribir); fetch_add sí"
        ),
        verdict,
        measured: vec![
            metric("rounds", rounds as f64, "count"),
            metric("expected_total", expected as f64, "increments"),
            metric("check_then_act_final", final_value as f64, "increments"),
            metric("check_then_act_lost", lost as f64, "increments"),
            metric("atomic_control_total", atomic_total as f64, "increments"),
        ],
        notes: vec![
            "safe Rust only: the shared value always lives behind a Mutex; what is \
             demonstrated is the logical race of releasing the lock between read and write"
                .to_string(),
            "deterministic by construction: the Barrier guarantees both reads happen \
             before either write, so every round loses exactly one increment"
                .to_string(),
            "this is the pattern the lock-order/atomicity audits look for — a Mutex held \
             across neither the read nor the write is not protection"
                .to_string(),
        ],
    }
}

/// Holds `first` and tries to take `second` until `timeout`. Returns
/// `true` if both were obtained, `false` on timeout (the observed
/// deadlock). The caller drops `first` afterwards so peers can unwind.
fn try_second_until(second: &Mutex<u8>, timeout: Duration) -> bool {
    let t0 = Instant::now();
    loop {
        if let Ok(_theirs) = second.try_lock() {
            return true;
        }
        if t0.elapsed() >= timeout {
            return false;
        }
        thread::sleep(Duration::from_millis(1));
    }
}

/// `opposite == true`: thread 0 takes A then B, thread 1 takes B then A —
/// both hold a *distinct* first lock before the start barrier, then each
/// finds the other's lock busy → both time out.
///
/// `opposite == false`: both take A first, so they must rendezvous
/// *before* locking (waiting after lock would deadlock the barrier).
/// They then serialize on A and both acquire B → both succeed.
fn run_order(opposite: bool, timeout: Duration) -> (usize, usize, f64) {
    let a = Arc::new(Mutex::new(0u8));
    let b = Arc::new(Mutex::new(0u8));
    let barrier = Arc::new(Barrier::new(2));
    let t0 = Instant::now();

    let handles: Vec<_> = (0..2)
        .map(|i| {
            let a = Arc::clone(&a);
            let b = Arc::clone(&b);
            let barrier = Arc::clone(&barrier);
            thread::spawn(move || {
                if opposite {
                    // Distinct first locks → rendezvous → contend →
                    // rendezvous again *before* releasing.
                    //
                    // The release barrier is essential: without it the
                    // first thread to hit its deadline drops its lock and
                    // the peer's pending try_lock then succeeds, so one
                    // thread would report success and the other timeout
                    // (observed as a flaky failure under parallel load).
                    // Holding both first locks for the whole contention
                    // window makes "both timed out" deterministic.
                    let (first, second) = if i == 0 { (&*a, &*b) } else { (&*b, &*a) };
                    let mine = first.lock().unwrap_or_else(|p| p.into_inner());
                    barrier.wait();
                    let got_both = try_second_until(second, timeout);
                    barrier.wait();
                    drop(mine);
                    (got_both, !got_both)
                } else {
                    // Same order: rendezvous first, then serialize on A.
                    // No release barrier needed — they never hold
                    // different locks at once.
                    barrier.wait();
                    let mine = a.lock().unwrap_or_else(|p| p.into_inner());
                    let got_both = try_second_until(&b, timeout);
                    drop(mine);
                    (got_both, !got_both)
                }
            })
        })
        .collect();

    let mut got = 0;
    let mut timed_out = 0;
    for h in handles {
        let (g, t) = h.join().expect("worker panicked");
        got += usize::from(g);
        timed_out += usize::from(t);
    }
    (got, timed_out, t0.elapsed().as_secs_f64() * 1000.0)
}

pub fn deadlock(timeout_ms: u64) -> ExperimentResult {
    let timeout_ms = timeout_ms.max(50);
    let timeout = Duration::from_millis(timeout_ms);

    let (same_got, same_timeout, same_ms) = run_order(false, timeout);
    let (opp_got, opp_timeout, opp_ms) = run_order(true, timeout);

    let verdict = if same_timeout == 0 && same_got == 2 && opp_timeout == 2 && opp_got == 0 {
        format!(
            "deadlock DEMOSTRADO: orden opuesto bloqueó a los 2 hilos ({opp_ms:.0} ms ≥ \
             timeout {timeout_ms} ms) vs orden igual {same_ms:.0} ms con 2/2 éxitos"
        )
    } else {
        format!(
            "resultado inesperado: igual got={same_got}/to={same_timeout}, \
             opuesto got={opp_got}/to={opp_timeout} — revisar"
        )
    };

    ExperimentResult {
        name: "deadlock-opposite-lock-order".to_string(),
        hypothesis: format!(
            "2 hilos toman los mismos 2 Mutex en orden opuesto: con try_lock+deadline de \
             {timeout_ms} ms ambos reportan bloqueo; con el mismo orden, 2/2 obtienen \
             ambos candados"
        ),
        verdict,
        measured: vec![
            metric("timeout_ms", timeout_ms as f64, "ms"),
            metric("same_order_got_both", same_got as f64, "threads"),
            metric("same_order_timed_out", same_timeout as f64, "threads"),
            metric("same_order_ms", same_ms, "ms"),
            metric("opposite_order_got_both", opp_got as f64, "threads"),
            metric("opposite_order_timed_out", opp_timeout as f64, "threads"),
            metric("opposite_order_ms", opp_ms, "ms"),
        ],
        notes: vec![
            "the second acquisition uses try_lock against a deadline instead of a blocking \
             lock, so the demo observes the deadlock and unwinds instead of hanging the suite"
                .to_string(),
            "the control (same order) proves the machinery is not what stalls: only the \
             opposite order deadlocks"
                .to_string(),
            "harness-shape warning: the same-order control must rendezvous *before* \
             locking A, otherwise both threads deadlock on A + the barrier itself"
                .to_string(),
            "this is the exact hazard the lock-order tracker in `lockorder` flags before \
             it can happen"
                .to_string(),
        ],
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn check_then_act_loses_updates_and_atomic_does_not() {
        let r = lost_update(25);
        let expected = 50.0;
        assert_eq!(r.metric("expected_total"), Some(expected));
        // Deterministic: the Barrier forces both stale reads.
        assert_eq!(r.metric("check_then_act_final"), Some(25.0));
        assert_eq!(r.metric("check_then_act_lost"), Some(25.0));
        assert_eq!(r.metric("atomic_control_total"), Some(expected));
        assert!(r.verdict.contains("DEMOSTRADA"), "{}", r.verdict);
    }

    #[test]
    fn opposite_order_deadlocks_while_same_order_proceeds() {
        // Short deadline so the test stays fast; the shape is the same.
        let r = deadlock(120);
        assert_eq!(r.metric("same_order_got_both"), Some(2.0));
        assert_eq!(r.metric("same_order_timed_out"), Some(0.0));
        assert_eq!(r.metric("opposite_order_timed_out"), Some(2.0));
        assert_eq!(r.metric("opposite_order_got_both"), Some(0.0));
        assert!(r.verdict.contains("DEMOSTRADO"), "{}", r.verdict);
    }

    #[test]
    fn timeouts_are_clamped() {
        let r = deadlock(1);
        assert!(r.metric("timeout_ms").unwrap() >= 50.0);
    }
}
