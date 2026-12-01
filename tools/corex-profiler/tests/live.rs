//! Live Windows integration tests (run only on Windows hosts).
//!
//! These exercise the real Win32 collection path with the current process as
//! a known fixture. They assert timing bounds loosely: the profiler must be
//! fast on a normal desktop, but CI machines can be slow under load.

#![cfg(windows)]

use corex_profiler::model;
use corex_profiler::{platform, watch};
use std::time::Instant;

#[test]
fn snapshot_collects_live_processes_quickly() {
    let t = Instant::now();
    let procs = platform::collect_processes().expect("collection must succeed on Windows");
    let elapsed_ms = t.elapsed().as_millis();

    assert!(procs.len() > 10, "expected a populated process list");
    assert!(
        elapsed_ms < 5_000,
        "full snapshot took {elapsed_ms} ms — collection overhead too high"
    );

    let me = std::process::id();
    let own = procs
        .iter()
        .find(|p| p.identity.pid == me)
        .expect("the profiler must see itself");
    assert!(
        own.identity.creation_time_100ns > 0,
        "creation time must be resolved for the current process"
    );
    assert!(
        own.metrics.working_set_bytes.unwrap_or(0) > 0,
        "working set must be read"
    );
    assert!(
        own.metrics.private_bytes.unwrap_or(0) > 0,
        "private bytes must be read"
    );
    assert!(own.metrics.handles.unwrap_or(0) > 0, "handles must be read");
    assert!(
        own.metrics.kernel_time_100ns + own.metrics.user_time_100ns > 0,
        "CPU times must be read"
    );

    // PID + creation-time keys must be unique inside one sample.
    let mut keys: Vec<(u32, u64)> = procs
        .iter()
        .map(|p| (p.identity.pid, p.identity.creation_time_100ns))
        .collect();
    let before = keys.len();
    keys.sort();
    keys.dedup();
    assert_eq!(before, keys.len(), "identity keys must be unique");

    // No unredacted profile path may leak into evidence fields.
    if let Ok(home) = std::env::var("USERPROFILE") {
        for p in &procs {
            if p.identity.image_path.is_empty() {
                continue;
            }
            assert!(
                !p.identity.image_path.starts_with(&home),
                "path not redacted: {}",
                p.identity.image_path
            );
        }
    }
}

#[test]
fn window_counts_are_sane() {
    let counts = platform::collect_window_counts();
    for (pid, (visible, minimized)) in &counts {
        assert!(*pid > 0, "window attached to invalid pid");
        assert!(
            *minimized <= *visible,
            "minimized ({minimized}) must not exceed visible ({visible})"
        );
    }
}

#[test]
fn watch_delta_end_to_end_against_self() {
    let first = platform::collect_processes().expect("first sample");
    std::thread::sleep(std::time::Duration::from_millis(200));
    let second = platform::collect_processes().expect("second sample");

    let wall_100ns = 200 * 10_000; // 200 ms expressed in 100 ns ticks
    let samples = watch::build_watch_samples(&first, &second, wall_100ns, platform::logical_cpus());

    let me = std::process::id();
    let own = samples
        .iter()
        .find(|s| s.identity.pid == me)
        .expect("self must be present in both samples");
    assert!(
        own.cpu_kernel_pct.is_some(),
        "matched identity yields rates"
    );
    assert!(own.cpu_user_pct.is_some());
    assert!(own.cpu_kernel_pct.unwrap() >= 0.0);
    assert!(own.cpu_user_pct.unwrap() >= 0.0);
    assert!(own.cpu_lifetime_pct.is_some() || own.identity.creation_time_100ns == 0);
}

#[test]
fn os_version_is_reported() {
    let v = platform::os_version();
    assert!(v.starts_with("Windows"), "unexpected os_version: {v}");
    assert!(platform::logical_cpus() >= 1);
    let _ = model::now_filetime();
}
