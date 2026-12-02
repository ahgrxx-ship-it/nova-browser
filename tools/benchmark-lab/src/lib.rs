//! NORT CoreX Benchmark Lab — reproducible micro-benchmark engine.
//!
//! Modules:
//! - `stats` — descriptive statistics over per-replica samples (median,
//!   p95, CV, MAD);
//! - `engine` — calibration, warmup and the replicated measurement
//!   protocol;
//! - `scenarios` — deterministic built-in workloads (no I/O, no network);
//! - `report` — JSON/CSV writers and noise-aware before/after comparison.

pub mod engine;
pub mod report;
pub mod scenarios;
pub mod stats;
