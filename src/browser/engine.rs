/// Boundary for a future browser-engine adapter.
///
/// This is deliberately only a contract. No Chromium/CEF implementation exists yet.
pub trait BrowserEngine {
    type Error;

    fn engine_name(&self) -> &'static str;
}
