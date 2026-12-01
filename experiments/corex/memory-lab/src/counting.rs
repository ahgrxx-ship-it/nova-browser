//! Global allocation counters.
//!
//! `CountingAllocator` wraps the system allocator with relaxed atomics and
//! records every `alloc`/`dealloc`/`alloc_zeroed`/`realloc`. It performs no
//! allocation itself, so installing it as `#[global_allocator]` cannot
//! recurse.
//!
//! Counting rules (documented so numbers are never over-read):
//! - `allocs` counts *requests*, including successful `realloc`s;
//! - `requested_bytes` sums requested sizes (not allocator granularity);
//! - `live_bytes` is requested bytes currently outstanding;
//! - `peak_live_bytes` is the high-water mark since the last `reset_peak`;
//! - a failed allocation increments `failed` and changes nothing else.
//!
//! Harness noise: the experiment code itself (timers, checksums, report
//! building) allocates too. Deltas are only meaningful when the measured
//! work dominates it — every experiment states its magnitudes.

use serde::{Deserialize, Serialize};
use std::alloc::{GlobalAlloc, Layout, System};
use std::sync::atomic::{AtomicU64, Ordering};

static ALLOCS: AtomicU64 = AtomicU64::new(0);
static REQUESTED: AtomicU64 = AtomicU64::new(0);
static DEALLOCS: AtomicU64 = AtomicU64::new(0);
static LIVE: AtomicU64 = AtomicU64::new(0);
static PEAK: AtomicU64 = AtomicU64::new(0);
static FAILED: AtomicU64 = AtomicU64::new(0);

pub struct CountingAllocator;

fn record_alloc(size: u64) {
    ALLOCS.fetch_add(1, Ordering::Relaxed);
    REQUESTED.fetch_add(size, Ordering::Relaxed);
    let live = LIVE.fetch_add(size, Ordering::Relaxed) + size;
    PEAK.fetch_max(live, Ordering::Relaxed);
}

fn record_dealloc(size: u64) {
    DEALLOCS.fetch_add(1, Ordering::Relaxed);
    LIVE.fetch_sub(size, Ordering::Relaxed);
}

unsafe impl GlobalAlloc for CountingAllocator {
    unsafe fn alloc(&self, layout: Layout) -> *mut u8 {
        // SAFETY: forwarded verbatim to the system allocator.
        let ptr = unsafe { System.alloc(layout) };
        if ptr.is_null() {
            FAILED.fetch_add(1, Ordering::Relaxed);
        } else {
            record_alloc(layout.size() as u64);
        }
        ptr
    }

    unsafe fn dealloc(&self, ptr: *mut u8, layout: Layout) {
        record_dealloc(layout.size() as u64);
        // SAFETY: `ptr`/`layout` came from a matching allocation.
        unsafe { System.dealloc(ptr, layout) };
    }

    unsafe fn alloc_zeroed(&self, layout: Layout) -> *mut u8 {
        // SAFETY: forwarded verbatim to the system allocator.
        let ptr = unsafe { System.alloc_zeroed(layout) };
        if ptr.is_null() {
            FAILED.fetch_add(1, Ordering::Relaxed);
        } else {
            record_alloc(layout.size() as u64);
        }
        ptr
    }

    unsafe fn realloc(&self, ptr: *mut u8, layout: Layout, new_size: usize) -> *mut u8 {
        let old = layout.size() as u64;
        let new = new_size as u64;
        // SAFETY: `ptr`/`layout` came from a matching allocation.
        let out = unsafe { System.realloc(ptr, layout, new_size) };
        if out.is_null() {
            FAILED.fetch_add(1, Ordering::Relaxed);
            return out;
        }
        ALLOCS.fetch_add(1, Ordering::Relaxed);
        if new >= old {
            let grow = new - old;
            REQUESTED.fetch_add(grow, Ordering::Relaxed);
            let live = LIVE.fetch_add(grow, Ordering::Relaxed) + grow;
            PEAK.fetch_max(live, Ordering::Relaxed);
        } else {
            REQUESTED.fetch_sub(old - new, Ordering::Relaxed);
            LIVE.fetch_sub(old - new, Ordering::Relaxed);
        }
        out
    }
}

/// Immutable view of the counters at one instant.
#[derive(Debug, Clone, Copy, Default, PartialEq, Serialize, Deserialize)]
pub struct Counters {
    pub allocs: u64,
    pub requested_bytes: u64,
    pub deallocs: u64,
    pub live_bytes: u64,
    pub peak_live_bytes: u64,
    pub failed: u64,
}

/// Difference between two snapshots (after − before), clamping anything
/// that could underflow because counters are global and concurrent.
#[derive(Debug, Clone, Copy, Default, PartialEq, Serialize, Deserialize)]
pub struct CounterDelta {
    pub allocs: u64,
    pub requested_bytes: u64,
    pub deallocs: u64,
    pub live_bytes: i64,
    pub failed: u64,
}

pub fn snapshot() -> Counters {
    Counters {
        allocs: ALLOCS.load(Ordering::Relaxed),
        requested_bytes: REQUESTED.load(Ordering::Relaxed),
        deallocs: DEALLOCS.load(Ordering::Relaxed),
        live_bytes: LIVE.load(Ordering::Relaxed),
        peak_live_bytes: PEAK.load(Ordering::Relaxed),
        failed: FAILED.load(Ordering::Relaxed),
    }
}

/// Sets the peak watermark back to the current live bytes, so each
/// experiment measures its own high-water mark instead of the process's.
pub fn reset_peak() {
    let live = LIVE.load(Ordering::Relaxed);
    PEAK.store(live, Ordering::Relaxed);
}

pub fn delta(before: &Counters, after: &Counters) -> CounterDelta {
    CounterDelta {
        allocs: after.allocs.saturating_sub(before.allocs),
        requested_bytes: after.requested_bytes.saturating_sub(before.requested_bytes),
        deallocs: after.deallocs.saturating_sub(before.deallocs),
        live_bytes: after.live_bytes as i64 - before.live_bytes as i64,
        failed: after.failed.saturating_sub(before.failed),
    }
}

/// Convenience: `MiB` from bytes, for report metrics.
pub fn bytes_to_mib(bytes: u64) -> f64 {
    bytes as f64 / (1024.0 * 1024.0)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn delta_subtracts_componentwise() {
        let before = Counters {
            allocs: 100,
            requested_bytes: 1_000,
            deallocs: 90,
            live_bytes: 500,
            peak_live_bytes: 900,
            failed: 0,
        };
        let after = Counters {
            allocs: 110,
            requested_bytes: 2_500,
            deallocs: 95,
            live_bytes: 1_800,
            peak_live_bytes: 2_000,
            failed: 1,
        };
        let d = delta(&before, &after);
        assert_eq!(d.allocs, 10);
        assert_eq!(d.requested_bytes, 1_500);
        assert_eq!(d.deallocs, 5);
        assert_eq!(d.live_bytes, 1_300);
        assert_eq!(d.failed, 1);
    }

    #[test]
    fn delta_never_underflows_on_counter_reset() {
        // Counters are global: a concurrent reset between snapshots must
        // clamp, not wrap around to u64::MAX.
        let before = Counters {
            allocs: 50,
            ..Counters::default()
        };
        let after = Counters {
            allocs: 10,
            ..Counters::default()
        };
        assert_eq!(delta(&before, &after).allocs, 0);
    }

    #[test]
    fn bytes_to_mib_scales() {
        assert!((bytes_to_mib(1024 * 1024) - 1.0).abs() < 1e-12);
        assert_eq!(bytes_to_mib(0), 0.0);
    }
}
