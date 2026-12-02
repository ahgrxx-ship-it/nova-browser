//! Leak registry: label every live allocation site and report survivors.
//!
//! This is a *prototype* diagnostic, not a replacement for a real heap
//! profiler: it tracks values wrapped in [`Tracked`], so it only sees what
//! the developer chose to wrap. Its job in the lab is to prove the
//! detection workflow (register on creation, unregister on drop, list the
//! rest) with zero unsafe code.

use std::collections::BTreeMap;
use std::sync::Mutex;

static ENTRIES: Mutex<BTreeMap<usize, String>> = Mutex::new(BTreeMap::new());

fn lock_registry() -> std::sync::MutexGuard<'static, BTreeMap<usize, String>> {
    // A poisoned registry still holds valid data; reading it must not panic
    // (especially from `Drop`).
    ENTRIES
        .lock()
        .unwrap_or_else(|poisoned| poisoned.into_inner())
}

/// A labeled box that reports itself as leaked if it is forgotten
/// (`std::mem::forget`, `Box::leak`, a lost thread) instead of dropped.
pub struct Tracked<T> {
    inner: Option<Box<T>>,
    id: usize,
}

impl<T> Tracked<T> {
    pub fn new(label: impl Into<String>, value: T) -> Self {
        let boxed = Box::new(value);
        let id = &*boxed as *const T as usize;
        lock_registry().insert(id, label.into());
        Self {
            inner: Some(boxed),
            id,
        }
    }

    pub fn get(&self) -> &T {
        self.inner
            .as_deref()
            .expect("Tracked value present until drop")
    }

    pub fn id(&self) -> usize {
        self.id
    }
}

impl<T> Drop for Tracked<T> {
    fn drop(&mut self) {
        lock_registry().remove(&self.id);
    }
}

/// Every label whose `Tracked` wrapper was never dropped, sorted by id.
pub fn live_leaks() -> Vec<(usize, String)> {
    lock_registry()
        .iter()
        .map(|(id, label)| (*id, label.clone()))
        .collect()
}

pub fn leak_count() -> usize {
    lock_registry().len()
}

/// Clears the registry (test hygiene only — does not free forgotten data).
pub fn reset() {
    lock_registry().clear();
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn dropped_values_leave_no_leak() {
        reset();
        {
            let t = Tracked::new("dropped", vec![0u8; 64]);
            assert_eq!(t.get().len(), 64);
            assert_eq!(leak_count(), 1);
        }
        assert_eq!(leak_count(), 0, "drop must unregister");
    }

    #[test]
    fn forgotten_values_are_reported() {
        reset();
        let t = Tracked::new("forgotten", [1u64; 8]);
        let id = t.id();
        std::mem::forget(t);
        let leaks = live_leaks();
        assert_eq!(leaks.len(), 1);
        assert_eq!(leaks[0].0, id);
        assert_eq!(leaks[0].1, "forgotten");
        // Small intentional leak (64 bytes) accepted for the demo.
        reset();
    }

    #[test]
    fn registry_is_sorted_and_resettable() {
        reset();
        let a = Tracked::new("a", 1u8);
        let b = Tracked::new("b", 2u8);
        let leaks = live_leaks();
        assert_eq!(leaks.len(), 2);
        assert!(leaks[0].0 < leaks[1].0, "sorted by id");
        drop(a);
        drop(b);
        assert_eq!(leak_count(), 0);
        reset();
    }
}
