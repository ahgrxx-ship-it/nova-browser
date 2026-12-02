//! NORT CoreX Concurrency Lab — measured synchronization strategies and
//! deterministic race/deadlock litmus tests. Standalone experiment crate:
//! it is never linked into the NORT browser.
//!
//! Everything here is **safe Rust**: the "races" and "deadlocks" below are
//! *demonstrated patterns* (check-then-act across a barrier, opposite lock
//! orders), not undefined behaviour. The lab shows that a detector can
//! recognize them and that the harness reproduces them every run.
//!
//! Modules:
//! - `atomics`  — counter throughput: `Mutex` vs atomic `fetch_add`;
//! - `channels` — message throughput: bounded vs unbounded `mpsc`;
//! - `litmus`   — deterministic lost-update and deadlock demonstrations;
//! - `lockorder`— lock-order graph that flags cycles before they hang;
//! - `report`   — JSON evidence writer (`corex-concurrency-lab/1`).

pub mod atomics;
pub mod channels;
pub mod litmus;
pub mod lockorder;
pub mod report;
