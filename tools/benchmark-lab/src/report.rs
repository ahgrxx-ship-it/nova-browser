//! Report structures, writers and before/after comparison.
//!
//! Comparison verdicts are noise-aware: a delta only counts as a change
//! when it exceeds the combined measurement noise of both runs (their CV),
//! so ordinary scheduler/turbo jitter is never reported as a regression.

use crate::engine::ScenarioResult;
use serde::{Deserialize, Serialize};
use std::fs::File;
use std::io::{BufWriter, Write};
use std::time::{SystemTime, UNIX_EPOCH};

pub const SCHEMA: &str = "corex-benchmark-lab/1";

#[derive(Debug, Serialize, Deserialize)]
pub struct Meta {
    pub tool: String,
    pub tool_version: String,
    pub os: String,
    pub arch: String,
    pub logical_cpus: u32,
    /// UTC timestamp (ISO-8601, seconds precision).
    pub date_utc: String,
    pub replicas: u32,
    pub target_replica_ms: u64,
    pub warmup: u32,
    /// Free-form caveats (e.g. "quick mode", "machine under load").
    pub notes: Vec<String>,
}

#[derive(Debug, Serialize, Deserialize)]
pub struct Report {
    pub schema: String,
    pub meta: Meta,
    pub results: Vec<ScenarioResult>,
}

pub fn build_meta(replicas: u32, target_replica_ms: u64, warmup: u32, notes: Vec<String>) -> Meta {
    Meta {
        tool: "NORT CoreX Benchmark Lab".to_string(),
        tool_version: env!("CARGO_PKG_VERSION").to_string(),
        os: std::env::consts::OS.to_string(),
        arch: std::env::consts::ARCH.to_string(),
        logical_cpus: std::thread::available_parallelism()
            .map(|n| n.get() as u32)
            .unwrap_or(1),
        date_utc: now_utc_iso(),
        replicas,
        target_replica_ms,
        warmup,
        notes,
    }
}

pub fn build_report(meta: Meta, results: Vec<ScenarioResult>) -> Report {
    Report {
        schema: SCHEMA.to_string(),
        meta,
        results,
    }
}

pub fn write_json(report: &Report, path: &str) -> Result<(), String> {
    let file = File::create(path).map_err(|e| format!("cannot create {path}: {e}"))?;
    let mut writer = BufWriter::new(file);
    serde_json::to_writer_pretty(&mut writer, report)
        .map_err(|e| format!("json encode error: {e}"))?;
    writer.flush().map_err(|e| format!("json flush error: {e}"))
}

pub fn read_json(path: &str) -> Result<Report, String> {
    let data = std::fs::read_to_string(path).map_err(|e| format!("cannot read {path}: {e}"))?;
    let report: Report =
        serde_json::from_str(&data).map_err(|e| format!("cannot parse {path}: {e}"))?;
    if report.schema != SCHEMA {
        return Err(format!(
            "unsupported schema {:?} in {path} (expected {SCHEMA})",
            report.schema
        ));
    }
    Ok(report)
}

const CSV_HEADER: &str = "scenario,iters_per_replica,replicas,median_ns,min_ns,max_ns,mean_ns,p95_ns,stddev_ns,cv_pct,mad_ns,unstable";

pub fn write_csv(report: &Report, path: &str) -> Result<(), String> {
    let file = File::create(path).map_err(|e| format!("cannot create {path}: {e}"))?;
    let mut writer = BufWriter::new(file);
    writeln!(writer, "{CSV_HEADER}").map_err(|e| format!("csv header error: {e}"))?;
    for r in &report.results {
        let s = &r.stats;
        writeln!(
            writer,
            "{},{},{},{:.3},{:.3},{:.3},{:.3},{:.3},{:.3},{:.3},{:.3},{}",
            csv_field(&r.name),
            r.iters_per_replica,
            s.replicas,
            s.median,
            s.min,
            s.max,
            s.mean,
            s.p95,
            s.stddev,
            s.cv_pct,
            s.mad,
            r.unstable
        )
        .map_err(|e| format!("csv write error: {e}"))?;
    }
    writer.flush().map_err(|e| format!("csv flush error: {e}"))
}

/// RFC 4180 field escaping (commas, quotes and newlines force quoting).
pub fn csv_field(s: &str) -> String {
    if s.contains(',') || s.contains('"') || s.contains('\n') || s.contains('\r') {
        format!("\"{}\"", s.replace('"', "\"\""))
    } else {
        s.to_string()
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
pub enum Verdict {
    /// Delta exceeded noise in the improving direction.
    Improvement,
    /// Delta exceeded noise in the regressing direction.
    Regression,
    /// |delta| within combined noise: no claim possible.
    NoChange,
    /// Scenario missing on one side.
    MissingInBefore,
    MissingInAfter,
}

impl Verdict {
    pub fn as_str(self) -> &'static str {
        match self {
            Verdict::Improvement => "IMPROVED",
            Verdict::Regression => "REGRESSED",
            Verdict::NoChange => "no change",
            Verdict::MissingInBefore => "new (no baseline)",
            Verdict::MissingInAfter => "missing now",
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Comparison {
    pub scenario: String,
    pub before_median_ns: Option<f64>,
    pub after_median_ns: Option<f64>,
    /// Positive = slower after the change (regression direction).
    pub delta_pct: f64,
    /// Minimum delta (in %) distinguishable from noise for this pair.
    pub noise_pct: f64,
    pub verdict: Verdict,
}

/// Compares two reports scenario by scenario using the **median**.
///
/// `noise_pct` = max(base noise floor, max CV of both runs). A delta must
/// exceed it to be called an improvement or regression; below it the honest
/// answer is "no change" — this is the rule that keeps turbo/scheduler
/// jitter from producing fake wins or fake alarms.
pub fn compare(before: &Report, after: &Report) -> Vec<Comparison> {
    const NOISE_FLOOR_PCT: f64 = 2.0;
    let mut out = Vec::new();

    let mut names: Vec<&str> = before.results.iter().map(|r| r.name.as_str()).collect();
    for r in &after.results {
        if !names.contains(&r.name.as_str()) {
            names.push(r.name.as_str());
        }
    }
    names.sort_unstable();

    for name in names {
        let b = before.results.iter().find(|r| r.name == name);
        let a = after.results.iter().find(|r| r.name == name);
        let cmp = match (b, a) {
            (Some(b), Some(a)) => {
                let bmed = b.stats.median;
                let amed = a.stats.median;
                let delta_pct = if bmed > 0.0 {
                    (amed - bmed) / bmed * 100.0
                } else {
                    0.0
                };
                let noise_pct = NOISE_FLOOR_PCT.max(b.stats.cv_pct.max(a.stats.cv_pct));
                // Lower ns/iter is better: a negative delta is an improvement.
                let verdict = if delta_pct.abs() <= noise_pct {
                    Verdict::NoChange
                } else if delta_pct < 0.0 {
                    Verdict::Improvement
                } else {
                    Verdict::Regression
                };
                Comparison {
                    scenario: name.to_string(),
                    before_median_ns: Some(bmed),
                    after_median_ns: Some(amed),
                    delta_pct,
                    noise_pct,
                    verdict,
                }
            }
            (None, Some(a)) => Comparison {
                scenario: name.to_string(),
                before_median_ns: None,
                after_median_ns: Some(a.stats.median),
                delta_pct: 0.0,
                noise_pct: 0.0,
                verdict: Verdict::MissingInBefore,
            },
            (Some(b), None) => Comparison {
                scenario: name.to_string(),
                before_median_ns: Some(b.stats.median),
                after_median_ns: None,
                delta_pct: 0.0,
                noise_pct: 0.0,
                verdict: Verdict::MissingInAfter,
            },
            (None, None) => unreachable!("name came from one of the reports"),
        };
        out.push(cmp);
    }
    out
}

/// Detects a systematic (machine-state) shift across the whole comparison.
///
/// When nearly every scenario moves in the same direction, the cause is
/// almost never seven independent code changes: it is a shared factor
/// (first-run cold caches, Defender scanning a fresh binary, CPU frequency
/// ramp, thermals). Observed live on 2026-12-01: two consecutive identical
/// runs of the same binary produced −4% to −11% on all 7 scenarios.
///
/// Returns `(median_delta_pct, comparable_count)` when ≥75% of comparable
/// scenarios share the same sign (and at least 4 exist), else `None`.
pub fn systematic_shift(cmp: &[Comparison]) -> Option<(f64, usize)> {
    let deltas: Vec<f64> = cmp
        .iter()
        .filter(|c| c.before_median_ns.is_some() && c.after_median_ns.is_some())
        .map(|c| c.delta_pct)
        .collect();
    if deltas.len() < 4 {
        return None;
    }
    let pos = deltas.iter().filter(|d| **d > 0.0).count();
    let neg = deltas.iter().filter(|d| **d < 0.0).count();
    let same = pos.max(neg);
    if same * 4 < deltas.len() * 3 {
        return None;
    }
    let stats = crate::stats::Stats::compute(deltas)?;
    Some((stats.median, stats.replicas))
}

/// Writes the comparison table to stdout.
pub fn print_comparison(cmp: &[Comparison]) {
    println!(
        "{:<20} {:>14} {:>14} {:>9} {:>9}  {}",
        "scenario", "before ns", "after ns", "delta%", "noise%", "verdict"
    );
    for c in cmp {
        let b = c
            .before_median_ns
            .map(|v| format!("{v:.1}"))
            .unwrap_or_else(|| "-".to_string());
        let a = c
            .after_median_ns
            .map(|v| format!("{v:.1}"))
            .unwrap_or_else(|| "-".to_string());
        println!(
            "{:<20} {:>14} {:>14} {:>8.2}% {:>8.2}%  {}",
            c.scenario,
            b,
            a,
            c.delta_pct,
            c.noise_pct,
            c.verdict.as_str()
        );
    }
}

/// Current UTC timestamp as ISO-8601 (seconds precision).
pub fn now_utc_iso() -> String {
    let secs = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_secs())
        .unwrap_or(0);
    epoch_to_iso(secs)
}

/// Days-from-civil algorithm (Howard Hinnant) → `YYYY-MM-DDTHH:MM:SSZ`.
fn epoch_to_iso(secs: u64) -> String {
    let days = (secs / 86_400) as i64;
    let rem = secs % 86_400;
    let (h, m, s) = (rem / 3600, (rem % 3600) / 60, rem % 60);

    let z = days + 719_468;
    let era = if z >= 0 { z } else { z - 146_096 } / 146_097;
    let doe = z - era * 146_097;
    let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146_096) / 365;
    let y = yoe + era * 400;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let d = doy - (153 * mp + 2) / 5 + 1;
    let mo = if mp < 10 { mp + 3 } else { mp - 9 };
    let y = if mo <= 2 { y + 1 } else { y };

    format!("{y:04}-{mo:02}-{d:02}T{h:02}:{m:02}:{s:02}Z")
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::stats::Stats;

    fn result(name: &str, median: f64, cv: f64) -> ScenarioResult {
        ScenarioResult {
            name: name.to_string(),
            description: "test".to_string(),
            iters_per_replica: 100,
            ns_per_iter: vec![median],
            stats: Stats {
                min: median,
                max: median,
                mean: median,
                median,
                p95: median,
                stddev: median * cv / 100.0,
                cv_pct: cv,
                mad: 0.0,
                replicas: 1,
            },
            checksum: 42,
            unstable: cv > 5.0,
        }
    }

    fn report(results: Vec<ScenarioResult>) -> Report {
        build_report(build_meta(5, 50, 1, vec![]), results)
    }

    #[test]
    fn improvement_requires_exceeding_noise() {
        // 10% faster with 1% noise on both sides: real improvement.
        let before = report(vec![result("a", 1000.0, 1.0)]);
        let after = report(vec![result("a", 900.0, 1.0)]);
        let cmp = compare(&before, &after);
        assert_eq!(cmp[0].verdict, Verdict::Improvement);
        assert!((cmp[0].delta_pct + 10.0).abs() < 1e-9);
    }

    #[test]
    fn jitter_within_noise_is_no_change() {
        // 3% faster but 6% CV: indistinguishable from noise.
        let before = report(vec![result("a", 1000.0, 6.0)]);
        let after = report(vec![result("a", 970.0, 6.0)]);
        let cmp = compare(&before, &after);
        assert_eq!(cmp[0].verdict, Verdict::NoChange);
        assert!(cmp[0].noise_pct >= 6.0);
    }

    #[test]
    fn regression_is_detected() {
        let before = report(vec![result("a", 1000.0, 1.0)]);
        let after = report(vec![result("a", 1200.0, 1.0)]);
        let cmp = compare(&before, &after);
        assert_eq!(cmp[0].verdict, Verdict::Regression);
        assert!((cmp[0].delta_pct - 20.0).abs() < 1e-9);
    }

    #[test]
    fn missing_scenarios_are_flagged_not_dropped() {
        let before = report(vec![result("old", 100.0, 1.0)]);
        let after = report(vec![result("new", 100.0, 1.0)]);
        let cmp = compare(&before, &after);
        assert_eq!(cmp.len(), 2);
        let old = cmp.iter().find(|c| c.scenario == "old").unwrap();
        let new = cmp.iter().find(|c| c.scenario == "new").unwrap();
        assert_eq!(old.verdict, Verdict::MissingInAfter);
        assert_eq!(new.verdict, Verdict::MissingInBefore);
    }

    #[test]
    fn json_roundtrip_preserves_everything() {
        let rep = report(vec![result("a", 123.456, 2.5)]);
        let dir = std::env::temp_dir().join("corex-bench-test");
        std::fs::create_dir_all(&dir).unwrap();
        let path = dir.join("report.json");
        let path_str = path.to_string_lossy().to_string();
        write_json(&rep, &path_str).expect("write");
        let back = read_json(&path_str).expect("read");
        assert_eq!(back.schema, SCHEMA);
        assert_eq!(back.results.len(), 1);
        assert!((back.results[0].stats.median - 123.456).abs() < 1e-9);
        assert_eq!(back.results[0].name, "a");
        let _ = std::fs::remove_file(&path);
    }

    #[test]
    fn csv_escaping_and_content() {
        assert_eq!(csv_field("plain"), "plain");
        assert_eq!(csv_field("a,b"), "\"a,b\"");
        assert_eq!(csv_field("say \"hi\""), "\"say \"\"hi\"\"\"");
        let rep = report(vec![result("alloc-free-4k", 500.0, 1.5)]);
        let dir = std::env::temp_dir().join("corex-bench-test");
        std::fs::create_dir_all(&dir).unwrap();
        let path = dir.join("report.csv");
        let path_str = path.to_string_lossy().to_string();
        write_csv(&rep, &path_str).expect("write");
        let content = std::fs::read_to_string(&path_str).expect("read");
        assert!(content.starts_with(CSV_HEADER));
        assert!(content.contains("alloc-free-4k,100,1,500.000"));
        let _ = std::fs::remove_file(&path);
    }

    #[test]
    fn epoch_conversion_is_plausible() {
        // 2026-12-01T00:00:00Z = 1796160000 (verified by date arithmetic).
        let iso = epoch_to_iso(1_796_160_000);
        assert!(iso.starts_with("2026-12-01T"), "got {iso}");
        assert!(iso.ends_with('Z'));
        assert_eq!(iso.len(), 20);
    }

    #[test]
    fn systematic_shift_flags_uniform_direction() {
        // The observed 2026-12-01 pattern: every scenario ~5% faster.
        let before = report(vec![
            result("a", 1000.0, 2.0),
            result("b", 2000.0, 2.0),
            result("c", 3000.0, 2.0),
            result("d", 4000.0, 2.0),
        ]);
        let after = report(vec![
            result("a", 950.0, 2.0),
            result("b", 1900.0, 2.0),
            result("c", 2850.0, 2.0),
            result("d", 3800.0, 2.0),
        ]);
        let cmp = compare(&before, &after);
        let shift = systematic_shift(&cmp).expect("uniform shift detected");
        assert!((shift.0 + 5.0).abs() < 1e-6, "median delta = {}", shift.0);
        assert_eq!(shift.1, 4);
    }

    #[test]
    fn systematic_shift_ignores_mixed_directions() {
        let before = report(vec![
            result("a", 1000.0, 1.0),
            result("b", 1000.0, 1.0),
            result("c", 1000.0, 1.0),
            result("d", 1000.0, 1.0),
        ]);
        let after = report(vec![
            result("a", 900.0, 1.0),
            result("b", 1100.0, 1.0),
            result("c", 900.0, 1.0),
            result("d", 1100.0, 1.0),
        ]);
        let cmp = compare(&before, &after);
        assert!(
            systematic_shift(&cmp).is_none(),
            "50/50 split is not a shift"
        );
    }

    #[test]
    fn systematic_shift_needs_at_least_four_comparables() {
        let before = report(vec![result("a", 1000.0, 1.0), result("b", 1000.0, 1.0)]);
        let after = report(vec![result("a", 900.0, 1.0), result("b", 900.0, 1.0)]);
        let cmp = compare(&before, &after);
        assert!(systematic_shift(&cmp).is_none(), "too few to judge");
    }
}
