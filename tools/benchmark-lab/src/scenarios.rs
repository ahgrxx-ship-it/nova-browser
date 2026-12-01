//! Built-in benchmark scenarios.
//!
//! Design rules:
//! - **Deterministic**: fixed inputs, seeded generators — two runs on the
//!   same machine measure the same work.
//! - **No I/O, no network, no sleeping**: only CPU and memory work that is
//!   relevant to a browser's hot paths (allocation, copying, hashing,
//!   parsing, sorting, UTF-8 validation).
//! - **Self-verifying**: each batch returns a checksum; a scenario whose
//!   work were optimized away would show it.

use crate::engine::Scenario;
use std::hash::Hasher;
use std::hint::black_box;
use std::sync::OnceLock;

/// Deterministic linear congruential generator (numerical recipes).
struct Lcg(u64);

impl Lcg {
    fn next(&mut self) -> u64 {
        self.0 = self
            .0
            .wrapping_mul(6364136223846793005)
            .wrapping_add(1442695040888963407);
        self.0 >> 33
    }
}

pub struct AllocFree;

impl Scenario for AllocFree {
    fn name(&self) -> &str {
        "alloc-free-4k"
    }
    fn description(&self) -> &str {
        "allocate, fill and drop a 4 KiB-capacity Vec (allocator hot path)"
    }
    fn run_batch(&self, iters: u64) -> u64 {
        let mut acc: u64 = 0;
        for _ in 0..iters {
            let mut v: Vec<u64> = Vec::with_capacity(512);
            for i in 0..512u64 {
                v.push(i);
            }
            acc = acc.wrapping_add(v[511]);
        }
        black_box(acc)
    }
}

pub struct MemCopy1M;

impl Scenario for MemCopy1M {
    fn name(&self) -> &str {
        "memcpy-1m"
    }
    fn description(&self) -> &str {
        "copy a 1 MiB buffer (page-cache-hot memory bandwidth)"
    }
    fn run_batch(&self, iters: u64) -> u64 {
        let mut src = vec![0xAAu8; 1 << 20];
        let mut dst = vec![0u8; 1 << 20];
        for _ in 0..iters {
            dst.copy_from_slice(&src);
            // Mutate one byte so the next copy cannot be elided or CSE'd.
            src[0] = src[0].wrapping_add(1);
        }
        black_box(dst[0] as u64)
    }
}

pub struct HashStrings;

impl Scenario for HashStrings {
    fn name(&self) -> &str {
        "hash-strings"
    }
    fn description(&self) -> &str {
        "hash 64 representative short strings with SipHash (std hasher)"
    }
    fn run_batch(&self, iters: u64) -> u64 {
        let mut acc: u64 = 0;
        for _ in 0..iters {
            let mut h = std::collections::hash_map::DefaultHasher::new();
            for s in SAMPLE_STRINGS {
                std::hash::Hash::hash(s, &mut h);
            }
            acc ^= h.finish();
        }
        black_box(acc)
    }
}

/// 64 short strings resembling URLs, identifiers and selector fragments.
static SAMPLE_STRINGS: [&str; 64] = [
    "https://example.com/path?query=1",
    "div.content.main-article",
    "#app-root > section",
    "user-session-token-8f3a",
    "GET /api/v1/courses?page=2",
    "webkit-font-smoothing",
    "moz://local-file-asset",
    "application/json; charset=utf-8",
    "core-x-laboratory/0.1",
    "mission-020-benchmark",
    "0x7ffd3a9e04c0",
    "utf8-validated-chunk",
    "cache-control",
    "accept-language=es-ES,es;q=0.9",
    "scrollY=1248",
    "pointerdown",
    "requestAnimationFrame",
    "IntersectionObserver",
    "localStorage.getItem",
    "sessionStorage.clear",
    "indexeddb-open",
    "content-visibility:auto",
    "contain-intrinsic-size",
    "subgrid-template-rows",
    "backdrop-filter:blur(12px)",
    "color-scheme:dark light",
    "prefers-reduced-motion",
    "will-change:transform",
    "overflow-anchor:none",
    "text-wrap:balance",
    "houdini.paint-worklet",
    "wasm-simd-intrinsics",
    "structuredClone(message)",
    "performance.measureUserAgentSpecificMemory",
    "navigator.scheduling.isInputPending",
    "scheduler.postTask(priority)",
    "BroadcastChannel('corex')",
    "SharedArrayBuffer(65536)",
    "Atomics.waitAsync(index)",
    "WebAssembly.instantiate(bytes)",
    "crypto.subtle.digest(SHA-256)",
    "ReadableStream.tee()",
    "TransformStream.flush()",
    "CompressionStream('gzip')",
    "AbortSignal.timeout(5000)",
    "Intl.RelativeTimeFormat",
    "ArrayBuffer.transfer(1024)",
    "Uint8Array.fromBase64(str)",
    "Object.groupBy(items, fn)",
    "Promise.withResolvers()",
    "Iterator.range(0, 100)",
    "Temporal.Instant.fromEpochSeconds",
    "URL.canParse(input)",
    "WebSocket(url, protocol)",
    "EventSource.onmessage",
    "fetch(url, {keepalive:true})",
    "Headers.append('X-CoreX','1')",
    "Request.cache='force-cache'",
    "Response.redirect(url,302)",
    "FormData.append('file', blob)",
    "FileReader.readAsText()",
    "Blob.slice(0, 4096)",
    "structuredSerializeWithTransfer",
    "postMessage(worker, ports)",
];

pub struct JsonRoundtrip;

impl Scenario for JsonRoundtrip {
    fn name(&self) -> &str {
        "json-roundtrip"
    }
    fn description(&self) -> &str {
        "parse and re-serialize a ~2 KiB JSON document (serde_json)"
    }
    fn run_batch(&self, iters: u64) -> u64 {
        let mut acc: u64 = 0;
        for _ in 0..iters {
            let v: serde_json::Value = serde_json::from_str(DOC).expect("static doc parses");
            let out = serde_json::to_string(&v).expect("value serializes");
            acc = acc.wrapping_add(out.len() as u64);
        }
        black_box(acc)
    }
}

/// A document shaped like a typical API payload (course + modules + items).
static DOC: &str = r#"{
  "id": "course-020",
  "title": "Project CORE-X Laboratory",
  "published": true,
  "credits": 6,
  "tags": ["systems", "performance", "windows", "rust", "benchmarking"],
  "schedule": {"start": "2026-12-01", "end": "2027-01-31", "sessions": 12},
  "modules": [
    {"id": 1, "title": "Process diagnostics", "minutes": 90, "items": [
      {"kind": "reading", "url": "https://example.com/m020/r1", "required": true},
      {"kind": "lab", "url": "https://example.com/m020/l1", "required": true}
    ]},
    {"id": 2, "title": "Benchmark methodology", "minutes": 75, "items": [
      {"kind": "reading", "url": "https://example.com/m020/r2", "required": false},
      {"kind": "quiz", "questions": 10, "pass_score": 80}
    ]},
    {"id": 3, "title": "Memory and concurrency", "minutes": 120, "items": [
      {"kind": "lab", "url": "https://example.com/m020/l3", "required": true},
      {"kind": "discussion", "threads": 4, "moderated": true}
    ]}
  ],
  "instructors": [
    {"name": "CoreX Lab", "email": "lab@example.org", "office_hours": "Tue 10:00-12:00"},
    {"name": "Perf Group", "email": "perf@example.org", "office_hours": "Thu 15:00-16:30"}
  ],
  "metadata": {"version": "1.4.2", "revision": 17, "checksum": "9f2c-aa41-be07",
               "features": {"labs": true, "grader": false, "analytics": true}}
}"#;

pub struct Sort10k;

impl Scenario for Sort10k {
    fn name(&self) -> &str {
        "sort-10k"
    }
    fn description(&self) -> &str {
        "deterministic LCG shuffle + sort_unstable of 10,000 u64"
    }
    fn run_batch(&self, iters: u64) -> u64 {
        let mut rng = Lcg(0x5EED_0200);
        let mut buf: Vec<u64> = (0..10_000).map(|_| rng.next()).collect();
        let mut acc: u64 = 0;
        for _ in 0..iters {
            buf.sort_unstable();
            acc = acc.wrapping_add(buf[9_999]);
            // Re-shuffle cheaply so every iteration sorts real disorder.
            for i in (1..buf.len()).rev() {
                let j = (rng.next() as usize) % (i + 1);
                buf.swap(i, j);
            }
        }
        black_box(acc)
    }
}

pub struct Utf8Validate;

impl Scenario for Utf8Validate {
    fn name(&self) -> &str {
        "utf8-validate-64k"
    }
    fn description(&self) -> &str {
        "UTF-8 validate a 64 KiB multilingual text buffer"
    }
    fn run_batch(&self, iters: u64) -> u64 {
        let text = text_64k();
        let mut acc: u64 = 0;
        for _ in 0..iters {
            if std::str::from_utf8(text).is_ok() {
                acc = acc.wrapping_add(1);
            }
        }
        black_box(acc)
    }
}

/// ~64 KiB of valid UTF-8, built once from a repeated multilingual seed.
fn text_64k() -> &'static [u8] {
    static CACHE: OnceLock<Vec<u8>> = OnceLock::new();
    CACHE.get_or_init(|| {
        let seed = "Rendimiento y diagnóstico de sistemas · Núcleo CORE-X · ñ á é í ó ú ü ° ± \
                    Ω λ π ∑ ≈ ≠ ≤ ≥ 中文测试 ひらがな Кириллица 🚀 — ";
        let mut buf: Vec<u8> = Vec::with_capacity(64 * 1024);
        while buf.len() < 64 * 1024 {
            buf.extend_from_slice(seed.as_bytes());
        }
        buf.truncate(64 * 1024);
        // Truncating could split a multilingual char; trim to a boundary.
        while !buf.is_empty() && std::str::from_utf8(&buf).is_err() {
            buf.pop();
        }
        buf
    })
}

pub struct ParseFloats;

impl Scenario for ParseFloats {
    fn name(&self) -> &str {
        "parse-floats-1k"
    }
    fn description(&self) -> &str {
        "parse 1,000 decimal strings to f64 (layout/telemetry numbers)"
    }
    fn run_batch(&self, iters: u64) -> u64 {
        let strs = float_strings();
        let mut acc: u64 = 0;
        for _ in 0..iters {
            for s in strs {
                if let Ok(v) = s.parse::<f64>() {
                    acc = acc.wrapping_add(v.to_bits());
                }
            }
        }
        black_box(acc)
    }
}

/// 1,000 varied decimal literals, generated once with a seeded LCG.
fn float_strings() -> &'static [String] {
    static CACHE: OnceLock<Vec<String>> = OnceLock::new();
    CACHE.get_or_init(|| {
        let mut rng = Lcg(0xF10A_7000);
        (0..1000)
            .map(|_| {
                let int = rng.next() % 1_000_000;
                let frac = rng.next() % 10_000;
                let sign = if rng.next() & 1 == 1 { "-" } else { "" };
                format!("{sign}{int}.{frac:04}")
            })
            .collect()
    })
}

/// All scenarios, in stable report order.
pub fn all() -> Vec<Box<dyn Scenario>> {
    vec![
        Box::new(AllocFree),
        Box::new(MemCopy1M),
        Box::new(HashStrings),
        Box::new(JsonRoundtrip),
        Box::new(Sort10k),
        Box::new(Utf8Validate),
        Box::new(ParseFloats),
    ]
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn registry_is_nonempty_and_names_unique() {
        let scenarios = all();
        assert!(scenarios.len() >= 5);
        let mut names: Vec<String> = scenarios.iter().map(|s| s.name().to_string()).collect();
        let before = names.len();
        names.sort();
        names.dedup();
        assert_eq!(before, names.len(), "scenario names must be unique");
    }

    #[test]
    fn every_scenario_runs_deterministically() {
        for s in all() {
            let a = s.run_batch(3);
            let b = s.run_batch(3);
            // Deterministic scenarios must repeat their checksum.
            assert_eq!(a, b, "{} is not deterministic", s.name());
            assert_ne!(a, 0, "{} did no observable work", s.name());
            assert!(!s.description().is_empty());
        }
    }

    #[test]
    fn text_buffer_is_valid_utf8_near_64k() {
        let t = text_64k();
        assert!(std::str::from_utf8(t).is_ok());
        assert!(t.len() > 60_000, "buffer too small: {}", t.len());
    }

    #[test]
    fn float_strings_parse() {
        let strs = float_strings();
        assert_eq!(strs.len(), 1000);
        for s in strs.iter().take(50) {
            assert!(s.parse::<f64>().is_ok(), "bad float: {s}");
        }
    }

    #[test]
    fn json_document_parses() {
        let v: serde_json::Value = serde_json::from_str(DOC).expect("static doc");
        assert_eq!(v["id"], "course-020");
        assert_eq!(v["modules"].as_array().unwrap().len(), 3);
    }
}
