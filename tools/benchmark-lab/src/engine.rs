//! Benchmark execution engine: calibration, warmup, replicated batches.
//!
//! Protocol per scenario:
//! 1. **Calibrate** — double the iteration count until a batch takes at
//!    least ~half the target replica duration, then extrapolate so each
//!    replica lands near `target_replica_ms`. This keeps replicas long
//!    enough to drown timer granularity without manual tuning.
//! 2. **Warmup** — run `warmup` untimed batches so caches, branch
//!    predictors and the allocator reach steady state.
//! 3. **Replicate** — run `replicas` timed batches; each batch yields one
//!    `ns/iter` sample. The replica, not the iteration, is the unit of
//!    analysis (see `stats`).
//!
//! Every batch folds its work into a checksum that is passed through
//! `black_box` so the optimizer can never delete the measured work.

use crate::stats::Stats;
use serde::{Deserialize, Serialize};
use std::hint::black_box;
use std::time::{Duration, Instant};

pub trait Scenario: Send + Sync {
    /// Stable identifier used in reports and `--scenario` filters.
    fn name(&self) -> &str;
    /// One sentence describing exactly what one iteration does.
    fn description(&self) -> &str;
    /// Executes `iters` iterations and returns a checksum of the work done.
    fn run_batch(&self, iters: u64) -> u64;
}

#[derive(Debug, Clone)]
pub struct RunConfig {
    /// Number of timed batches (the sample count for statistics).
    pub replicas: u32,
    /// Desired wall time per timed batch.
    pub target_replica_ms: u64,
    /// Untimed batches before measuring.
    pub warmup: u32,
}

impl Default for RunConfig {
    fn default() -> Self {
        Self {
            replicas: 15,
            target_replica_ms: 200,
            warmup: 3,
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct ScenarioResult {
    pub name: String,
    pub description: String,
    /// Iterations executed per timed replica (fixed after calibration).
    pub iters_per_replica: u64,
    /// One entry per timed replica: nanoseconds per iteration.
    pub ns_per_iter: Vec<f64>,
    pub stats: Stats,
    /// Folded checksum of all batches (evidence the work really ran).
    pub checksum: u64,
    /// True when `cv_pct` exceeds the stability threshold: the numbers are
    /// reported anyway but must be read with care.
    pub unstable: bool,
}

/// CV above this percentage marks a scenario as unstable.
pub const STABILITY_CV_PCT: f64 = 5.0;

/// Iteration ceiling for calibration (guards against pathological loops).
const MAX_ITERS: u64 = 1 << 32;

/// Picks an iteration count so one batch lasts about `target`.
pub fn calibrate(scenario: &dyn Scenario, target: Duration) -> u64 {
    let mut iters: u64 = 1;
    loop {
        if iters >= MAX_ITERS {
            return MAX_ITERS;
        }
        let t0 = Instant::now();
        black_box(scenario.run_batch(iters));
        let elapsed = t0.elapsed();
        if elapsed >= target {
            // Extrapolate from the measured batch; a small floor keeps
            // trivially cheap scenarios from collapsing to ~0 iterations.
            let per_iter = elapsed.as_nanos() as f64 / iters as f64;
            let want = (target.as_nanos() as f64 / per_iter).ceil() as u64;
            return want.max(1);
        }
        // Batch too short: double and measure again.
        iters = iters.saturating_mul(2);
    }
}

/// Runs the full protocol for one scenario.
///
/// Errors instead of panicking when the configuration would produce no
/// samples: a report must never be built from an empty measurement set.
pub fn run_scenario(scenario: &dyn Scenario, cfg: &RunConfig) -> Result<ScenarioResult, String> {
    if cfg.replicas == 0 {
        return Err("replicas must be >= 1".to_string());
    }
    let target = Duration::from_millis(cfg.target_replica_ms.max(10));
    let iters = calibrate(scenario, target);

    let mut checksum: u64 = 0;
    for _ in 0..cfg.warmup {
        checksum = checksum.wrapping_add(scenario.run_batch(iters));
    }

    let mut ns_per_iter: Vec<f64> = Vec::with_capacity(cfg.replicas as usize);
    for _ in 0..cfg.replicas {
        let t0 = Instant::now();
        checksum = checksum.wrapping_add(scenario.run_batch(iters));
        let elapsed = t0.elapsed();
        ns_per_iter.push(elapsed.as_nanos() as f64 / iters as f64);
    }

    // Keep the checksum observable so the optimizer cannot prove the work
    // dead and elide it across the whole run.
    black_box(checksum);

    let stats = Stats::compute(ns_per_iter.clone()).ok_or("no samples collected")?;
    let unstable = stats.cv_pct > STABILITY_CV_PCT;

    Ok(ScenarioResult {
        name: scenario.name().to_string(),
        description: scenario.description().to_string(),
        iters_per_replica: iters,
        ns_per_iter,
        stats,
        checksum,
        unstable,
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A scenario with a known per-iteration cost: a fixed spin loop.
    struct KnownCost;

    impl Scenario for KnownCost {
        fn name(&self) -> &str {
            "known-cost"
        }
        fn description(&self) -> &str {
            "deterministic integer churn"
        }
        fn run_batch(&self, iters: u64) -> u64 {
            let mut acc: u64 = 0;
            for i in 0..iters {
                acc = acc.wrapping_add(i.wrapping_mul(2_654_435_761));
            }
            black_box(acc)
        }
    }

    #[test]
    fn calibration_produces_batches_near_target() {
        let cfg = RunConfig {
            replicas: 3,
            target_replica_ms: 20,
            warmup: 1,
        };
        let target = Duration::from_millis(cfg.target_replica_ms);
        let iters = calibrate(&KnownCost, target);
        assert!(iters >= 1);
        // A calibrated batch should not overshoot the target wildly.
        let t0 = Instant::now();
        black_box(KnownCost.run_batch(iters));
        let took = t0.elapsed();
        assert!(
            took <= target * 4,
            "calibrated batch took {took:?} for target {target:?}"
        );
    }

    #[test]
    fn full_run_yields_replica_samples_and_checksum() {
        let cfg = RunConfig {
            replicas: 5,
            target_replica_ms: 10,
            warmup: 1,
        };
        let result = run_scenario(&KnownCost, &cfg).expect("valid config runs");
        assert_eq!(result.ns_per_iter.len(), 5);
        assert!(result.iters_per_replica >= 1);
        assert!(result.stats.median > 0.0);
        assert_ne!(result.checksum, 0);
        assert_eq!(result.stats.replicas, 5);
    }

    #[test]
    fn zero_replicas_error_instead_of_panicking() {
        let cfg = RunConfig {
            replicas: 0,
            target_replica_ms: 10,
            warmup: 0,
        };
        // An empty measurement set must never reach a report.
        assert!(run_scenario(&KnownCost, &cfg).is_err());
    }
}
