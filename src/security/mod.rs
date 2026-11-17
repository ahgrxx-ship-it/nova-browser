//! Security principles for future engine integration.
//!
//! The scaffold does not implement a browser security boundary.
//! A future Chromium integration must preserve sandboxing and Site Isolation.
pub const SECURITY_BASELINE: &str =
    "Do not disable engine sandboxing or Site Isolation for performance.";
