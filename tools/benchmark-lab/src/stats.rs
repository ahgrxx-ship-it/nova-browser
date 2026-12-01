//! Descriptive statistics for benchmark replicas.
//!
//! The *replica* (one timed batch of iterations) is the unit of analysis:
//! individual iterations inside a batch are correlated and must not be
//! treated as independent samples. All values below operate on the vector
//! of per-replica `ns/iter` measurements.

use serde::{Deserialize, Serialize};

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Stats {
    pub min: f64,
    pub max: f64,
    pub mean: f64,
    pub median: f64,
    pub p95: f64,
    pub stddev: f64,
    /// Coefficient of variation in percent (`stddev / mean * 100`).
    pub cv_pct: f64,
    /// Median absolute deviation — robust spread, resistant to outliers.
    pub mad: f64,
    pub replicas: usize,
}

impl Stats {
    /// Computes every statistic from the per-replica samples.
    ///
    /// `samples` is consumed and sorted internally. Returns `None` when
    /// there are no samples (the caller must never invent one).
    pub fn compute(samples: Vec<f64>) -> Option<Self> {
        if samples.is_empty() {
            return None;
        }
        let n = samples.len();
        let mut sorted = samples.clone();
        sorted.sort_by(|a, b| a.partial_cmp(b).unwrap_or(std::cmp::Ordering::Equal));

        let min = sorted[0];
        let max = sorted[n - 1];
        let mean = samples.iter().sum::<f64>() / n as f64;
        let median = percentile_sorted(&sorted, 50.0);
        let p95 = percentile_sorted(&sorted, 95.0);

        let variance = if n > 1 {
            samples.iter().map(|x| (x - mean).powi(2)).sum::<f64>() / (n - 1) as f64
        } else {
            0.0
        };
        let stddev = variance.sqrt();
        let cv_pct = if mean > 0.0 {
            stddev / mean * 100.0
        } else {
            0.0
        };

        let devs: Vec<f64> = samples.iter().map(|x| (x - median).abs()).collect();
        let mut devs_sorted = devs;
        devs_sorted.sort_by(|a, b| a.partial_cmp(b).unwrap_or(std::cmp::Ordering::Equal));
        let mad = percentile_sorted(&devs_sorted, 50.0);

        Some(Self {
            min,
            max,
            mean,
            median,
            p95,
            stddev,
            cv_pct,
            mad,
            replicas: n,
        })
    }
}

/// Linear-interpolated percentile over an already sorted slice.
fn percentile_sorted(sorted: &[f64], pct: f64) -> f64 {
    if sorted.len() == 1 {
        return sorted[0];
    }
    let rank = pct / 100.0 * (sorted.len() - 1) as f64;
    let lo = rank.floor() as usize;
    let hi = rank.ceil() as usize;
    if lo == hi {
        sorted[lo]
    } else {
        let frac = rank - lo as f64;
        sorted[lo] * (1.0 - frac) + sorted[hi] * frac
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn median_and_percentiles_on_known_data() {
        // 1..=100: median = 50.5, p95 ≈ 95.05
        let samples: Vec<f64> = (1..=100).map(|x| x as f64).collect();
        let s = Stats::compute(samples).unwrap();
        assert!((s.median - 50.5).abs() < 1e-9);
        assert!((s.p95 - 95.05).abs() < 1e-9);
        assert_eq!(s.min, 1.0);
        assert_eq!(s.max, 100.0);
        assert!((s.mean - 50.5).abs() < 1e-9);
        assert_eq!(s.replicas, 100);
    }

    #[test]
    fn cv_reflects_spread() {
        let tight = Stats::compute(vec![100.0, 101.0, 99.0, 100.5, 99.5]).unwrap();
        assert!(tight.cv_pct < 1.0, "tight spread, got {}", tight.cv_pct);
        let loose = Stats::compute(vec![50.0, 150.0, 60.0, 140.0, 100.0]).unwrap();
        assert!(loose.cv_pct > 30.0, "loose spread, got {}", loose.cv_pct);
    }

    #[test]
    fn mad_is_outlier_resistant() {
        // One huge outlier moves the mean/stddev but barely moves mad.
        let with_outlier = Stats::compute(vec![10.0, 11.0, 10.5, 10.2, 1000.0]).unwrap();
        assert!(with_outlier.mad < 1.0, "mad = {}", with_outlier.mad);
        assert!(with_outlier.mean > 200.0, "mean pulled by outlier");
    }

    #[test]
    fn empty_input_is_none_not_zero() {
        assert!(Stats::compute(vec![]).is_none());
    }

    #[test]
    fn single_sample_has_zero_spread() {
        let s = Stats::compute(vec![42.0]).unwrap();
        assert_eq!(s.stddev, 0.0);
        assert_eq!(s.cv_pct, 0.0);
        assert_eq!(s.median, 42.0);
        assert_eq!(s.p95, 42.0);
    }
}
