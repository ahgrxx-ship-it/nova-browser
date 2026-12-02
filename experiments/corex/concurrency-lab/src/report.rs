//! Report structures and JSON writer for the Concurrency Lab.

use serde::{Deserialize, Serialize};
use std::fs::File;
use std::io::{BufWriter, Write};
use std::time::{SystemTime, UNIX_EPOCH};

pub const SCHEMA: &str = "corex-concurrency-lab/1";

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Metric {
    pub key: String,
    pub value: f64,
    pub unit: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct ExperimentResult {
    pub name: String,
    /// The claim under test.
    pub hypothesis: String,
    /// Measured outcome, computed from the numbers below (never asserted
    /// in advance).
    pub verdict: String,
    pub measured: Vec<Metric>,
    pub notes: Vec<String>,
}

impl ExperimentResult {
    pub fn metric(&self, key: &str) -> Option<f64> {
        self.measured.iter().find(|m| m.key == key).map(|m| m.value)
    }
}

pub fn metric(key: &str, value: f64, unit: &str) -> Metric {
    Metric {
        key: key.to_string(),
        value,
        unit: unit.to_string(),
    }
}

#[derive(Debug, Serialize, Deserialize)]
pub struct Meta {
    pub tool: String,
    pub tool_version: String,
    pub os: String,
    pub arch: String,
    pub logical_cpus: u32,
    pub date_utc: String,
    pub notes: Vec<String>,
}

#[derive(Debug, Serialize, Deserialize)]
pub struct Report {
    pub schema: String,
    pub meta: Meta,
    pub experiments: Vec<ExperimentResult>,
}

pub fn logical_cpus() -> u32 {
    std::thread::available_parallelism()
        .map(|n| n.get() as u32)
        .unwrap_or(1)
}

pub fn build_meta(notes: Vec<String>) -> Meta {
    Meta {
        tool: "NORT CoreX Concurrency Lab".to_string(),
        tool_version: env!("CARGO_PKG_VERSION").to_string(),
        os: std::env::consts::OS.to_string(),
        arch: std::env::consts::ARCH.to_string(),
        logical_cpus: logical_cpus(),
        date_utc: now_utc_iso(),
        notes,
    }
}

pub fn build_report(notes: Vec<String>, experiments: Vec<ExperimentResult>) -> Report {
    Report {
        schema: SCHEMA.to_string(),
        meta: build_meta(notes),
        experiments,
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

    fn sample() -> ExperimentResult {
        ExperimentResult {
            name: "sample".to_string(),
            hypothesis: "test".to_string(),
            verdict: "ok".to_string(),
            measured: vec![metric("x", 1.0, "count")],
            notes: vec![],
        }
    }

    #[test]
    fn json_roundtrip_preserves_experiments() {
        let rep = build_report(vec!["unit".to_string()], vec![sample()]);
        let dir = std::env::temp_dir().join("corex-concurrency-lab-test");
        std::fs::create_dir_all(&dir).unwrap();
        let path = dir.join("report.json");
        let path_str = path.to_string_lossy().to_string();
        write_json(&rep, &path_str).expect("write");
        let back = read_json(&path_str).expect("read");
        assert_eq!(back.schema, SCHEMA);
        assert_eq!(back.experiments.len(), 1);
        assert_eq!(back.experiments[0].verdict, "ok");
        assert_eq!(back.experiments[0].metric("x"), Some(1.0));
        let _ = std::fs::remove_file(&path);
    }

    #[test]
    fn wrong_schema_is_rejected() {
        let dir = std::env::temp_dir().join("corex-concurrency-lab-test");
        std::fs::create_dir_all(&dir).unwrap();
        let path = dir.join("bad.json");
        let path_str = path.to_string_lossy().to_string();
        std::fs::write(
            &path_str,
            "{\"schema\":\"other/9\",\"meta\":{},\"experiments\":[]}",
        )
        .unwrap();
        assert!(read_json(&path_str).is_err());
        let _ = std::fs::remove_file(&path);
    }

    #[test]
    fn date_is_iso_utc() {
        let iso = now_utc_iso();
        assert_eq!(iso.len(), 20);
        assert!(iso.ends_with('Z'));
        assert!(iso.contains('T'));
    }
}
