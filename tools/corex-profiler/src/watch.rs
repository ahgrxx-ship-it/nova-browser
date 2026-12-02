//! Interval-rate computation for watch mode.
//!
//! Rates are derived from cumulative Windows counters: each sample is diffed
//! against the previous observation of the *same* process identity (PID +
//! creation time). Processes that appeared since the last sample report
//! `None` instead of a misleading spike that would include pre-interval work.

use crate::model::{cpu_pct, ProcessSample};
use crate::platform::CollectedProcess;
use std::collections::HashMap;

/// Builds the samples for `curr`, using `prev` as the delta baseline.
///
/// `wall_100ns` is the real wall time between sample starts (0 on the first
/// sample, which therefore reports no rates).
pub fn build_watch_samples(
    prev: &[CollectedProcess],
    curr: &[CollectedProcess],
    wall_100ns: u64,
    logical_cpus: u32,
) -> Vec<ProcessSample> {
    let mut prev_by_key: HashMap<(u32, u64), &CollectedProcess> =
        HashMap::with_capacity(prev.len());
    for p in prev {
        prev_by_key.insert((p.identity.pid, p.identity.creation_time_100ns), p);
    }
    let now_100ns = crate::model::now_filetime();

    curr.iter()
        .map(|p| {
            let rates = if wall_100ns == 0 {
                None
            } else {
                prev_by_key
                    .get(&(p.identity.pid, p.identity.creation_time_100ns))
                    .map(|old| {
                        let dk = p
                            .metrics
                            .kernel_time_100ns
                            .saturating_sub(old.metrics.kernel_time_100ns);
                        let du = p
                            .metrics
                            .user_time_100ns
                            .saturating_sub(old.metrics.user_time_100ns);
                        let dio = p.metrics.io.saturating_delta(old.metrics.io);
                        (
                            cpu_pct(dk, wall_100ns, logical_cpus),
                            cpu_pct(du, wall_100ns, logical_cpus),
                            bytes_per_sec(dio.read_bytes, wall_100ns),
                            bytes_per_sec(dio.write_bytes, wall_100ns),
                        )
                    })
            };
            let (cpu_kernel_pct, cpu_user_pct, io_read_bps, io_write_bps) = match rates {
                Some((a, b, c, d)) => (Some(a), Some(b), Some(c), Some(d)),
                None => (None, None, None, None),
            };
            ProcessSample {
                identity: p.identity.clone(),
                metrics: p.metrics.clone(),
                cpu_kernel_pct,
                cpu_user_pct,
                cpu_lifetime_pct: crate::model::lifetime_cpu_pct(
                    p.metrics.kernel_time_100ns,
                    p.metrics.user_time_100ns,
                    p.identity.creation_time_100ns,
                    now_100ns,
                    logical_cpus,
                ),
                io_read_bps,
                io_write_bps,
            }
        })
        .collect()
}

/// Bytes per second from a byte delta over a 100 ns wall interval.
fn bytes_per_sec(delta_bytes: u64, wall_100ns: u64) -> f64 {
    if wall_100ns == 0 {
        return 0.0;
    }
    (delta_bytes as f64) * 10_000_000.0 / (wall_100ns as f64)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::model::{IoCounters, ProcessIdentity, ProcessMetrics};

    fn proc(pid: u32, creation: u64, kernel: u64, user: u64, io: IoCounters) -> CollectedProcess {
        CollectedProcess {
            identity: ProcessIdentity {
                pid,
                parent_pid: 0,
                creation_time_100ns: creation,
                name: "test.exe".into(),
                image_path: String::new(),
            },
            metrics: ProcessMetrics {
                kernel_time_100ns: kernel,
                user_time_100ns: user,
                io,
                ..ProcessMetrics::default()
            },
        }
    }

    #[test]
    fn first_sample_reports_no_rates() {
        let curr = vec![proc(1, 100, 5_000, 1_000, IoCounters::default())];
        let samples = build_watch_samples(&[], &curr, 0, 4);
        assert_eq!(samples.len(), 1);
        assert!(samples[0].cpu_kernel_pct.is_none());
        assert!(samples[0].cpu_user_pct.is_none());
        assert!(samples[0].io_read_bps.is_none());
    }

    #[test]
    fn matched_identity_yields_normalized_cpu() {
        let prev = vec![proc(1, 100, 10_000, 0, IoCounters::default())];
        // Delta of one full second kernel time over one second of wall time
        // on 4 logical CPUs = 25% of total capacity.
        let curr = vec![proc(1, 100, 10_000 + 10_000_000, 0, IoCounters::default())];
        let samples = build_watch_samples(&prev, &curr, 10_000_000, 4);
        let k = samples[0].cpu_kernel_pct.expect("rate present");
        assert!((k - 25.0).abs() < 1e-9);
        assert_eq!(samples[0].cpu_user_pct, Some(0.0));
    }

    #[test]
    fn reused_pid_without_matching_creation_gets_no_rate() {
        // Same PID, but the creation time changed: Windows recycled the PID
        // and the two observations are different processes.
        let prev = vec![proc(7, 100, 10_000, 0, IoCounters::default())];
        let curr = vec![proc(7, 999, 20_000, 0, IoCounters::default())];
        let samples = build_watch_samples(&prev, &curr, 10_000_000, 4);
        assert!(samples[0].cpu_kernel_pct.is_none());
    }

    #[test]
    fn counter_reset_never_produces_negative_cpu() {
        let prev = vec![proc(1, 100, 10_000_000, 0, IoCounters::default())];
        let curr = vec![proc(1, 100, 5_000_000, 0, IoCounters::default())];
        let samples = build_watch_samples(&prev, &curr, 10_000_000, 4);
        assert_eq!(samples[0].cpu_kernel_pct, Some(0.0));
    }

    #[test]
    fn io_rates_use_wall_time() {
        let prev = vec![proc(
            1,
            100,
            0,
            0,
            IoCounters {
                read_bytes: 1_000_000,
                ..IoCounters::default()
            },
        )];
        let curr = vec![proc(
            1,
            100,
            0,
            0,
            IoCounters {
                read_bytes: 2_000_000,
                ..IoCounters::default()
            },
        )];
        // 1 MB over exactly one second = 1 MB/s.
        let samples = build_watch_samples(&prev, &curr, 10_000_000, 4);
        let bps = samples[0].io_read_bps.expect("read rate");
        assert!((bps - 1_000_000.0).abs() < 1e-6);
    }
}
