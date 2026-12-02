//! NORT CoreX Memory Lab — allocation counting, leak registry and
//! measured strategy comparisons. Standalone experiment crate: it is
//! never linked into the NORT browser.
//!
//! Modules:
//! - `counting` — `#[global_allocator]` wrapper with atomic counters;
//! - `leak` — label registry that reports forgotten values;
//! - `experiments` — the measured comparisons (vec growth vs reserve,
//!   per-row strings vs arena, leak workflow, free-pattern retention);
//! - `report` — JSON evidence writer (`corex-memory-lab/1`).

pub mod counting;
pub mod experiments;
pub mod leak;
pub mod report;
