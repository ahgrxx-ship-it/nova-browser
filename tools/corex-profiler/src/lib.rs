//! NORT CoreX Profiler — low-overhead Windows process diagnostics.
//!
//! The crate is split into pure, testable logic (`model`, `tree`, `watch`,
//! `export`) and the platform layer (`platform`) that talks to Win32. The
//! binary in `src/main.rs` is a thin CLI over these modules.

pub mod export;
pub mod model;
pub mod platform;
pub mod tree;
pub mod watch;
