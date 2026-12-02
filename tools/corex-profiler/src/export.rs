//! JSON and CSV report writers.
//!
//! CSV rows are flushed after every sample so an interrupted long watch still
//! leaves usable evidence on disk. Paths pass through the same redaction
//! policy as collection: user profile roots never reach a committed file.

use crate::model::ProcessSample;
use serde::Serialize;
use std::fs::File;
use std::io::{BufWriter, Write};

pub const SCHEMA: &str = "corex-profiler/1";

#[derive(Debug, Serialize)]
pub struct Meta {
    pub tool: String,
    pub tool_version: String,
    pub os_version: String,
    pub logical_cpus: u32,
    pub interval_ms: Option<u32>,
    pub duration_sec: Option<u32>,
    /// PID of the profiler itself (its own cost is measurable from the data).
    pub self_pid: u32,
    /// Always true: image paths in this report have user roots redacted.
    pub paths_redacted: bool,
}

#[derive(Debug, Serialize)]
pub struct SampleBlock {
    pub index: u32,
    pub elapsed_ms: u64,
    /// Wall time spent collecting this sample — direct overhead evidence.
    pub collect_ms: u64,
    pub processes: Vec<ProcessSample>,
}

#[derive(Debug, Serialize)]
pub struct Report {
    pub schema: &'static str,
    pub mode: String,
    pub meta: Meta,
    pub samples: Vec<SampleBlock>,
}

pub fn build_report(mode: &str, meta: Meta, samples: Vec<SampleBlock>) -> Report {
    Report {
        schema: SCHEMA,
        mode: mode.to_string(),
        meta,
        samples,
    }
}

pub fn write_json(report: &Report, path: &str) -> Result<(), String> {
    let file = File::create(path).map_err(|e| format!("cannot create {path}: {e}"))?;
    let mut writer = BufWriter::new(file);
    serde_json::to_writer_pretty(&mut writer, report)
        .map_err(|e| format!("json encode error: {e}"))?;
    writer.flush().map_err(|e| format!("json flush error: {e}"))
}

const CSV_HEADER: &str = "sample_index,elapsed_ms,pid,parent_pid,creation_100ns,name,image_path,threads,handles,gdi_objects,user_objects,working_set_bytes,peak_working_set_bytes,private_bytes,kernel_time_100ns,user_time_100ns,cpu_lifetime_pct,cpu_kernel_pct,cpu_user_pct,io_read_ops,io_write_ops,io_other_ops,io_read_bytes,io_write_bytes,io_other_bytes,io_read_bps,io_write_bps,windows_visible,windows_minimized";

/// Incremental CSV writer (one row per process per sample).
pub struct CsvExport {
    writer: BufWriter<File>,
    path: String,
}

impl CsvExport {
    pub fn create(path: &str) -> Result<Self, String> {
        let file = File::create(path).map_err(|e| format!("cannot create {path}: {e}"))?;
        let mut writer = BufWriter::new(file);
        writeln!(writer, "{CSV_HEADER}").map_err(|e| format!("csv header error: {e}"))?;
        writer
            .flush()
            .map_err(|e| format!("csv flush error: {e}"))?;
        Ok(Self {
            writer,
            path: path.to_string(),
        })
    }

    pub fn append_sample(
        &mut self,
        index: u32,
        elapsed_ms: u64,
        samples: &[ProcessSample],
    ) -> Result<(), String> {
        for s in samples {
            writeln!(self.writer, "{}", row(index, elapsed_ms, s))
                .map_err(|e| format!("csv write error: {e}"))?;
        }
        self.writer
            .flush()
            .map_err(|e| format!("csv flush error: {e}"))
    }

    pub fn path(&self) -> &str {
        &self.path
    }
}

fn row(index: u32, elapsed_ms: u64, s: &ProcessSample) -> String {
    let m = &s.metrics;
    let fields: Vec<String> = vec![
        index.to_string(),
        elapsed_ms.to_string(),
        s.identity.pid.to_string(),
        s.identity.parent_pid.to_string(),
        s.identity.creation_time_100ns.to_string(),
        csv_field(&s.identity.name),
        csv_field(&s.identity.image_path),
        m.threads.to_string(),
        opt(&m.handles),
        opt(&m.gdi_objects),
        opt(&m.user_objects),
        opt(&m.working_set_bytes),
        opt(&m.peak_working_set_bytes),
        opt(&m.private_bytes),
        m.kernel_time_100ns.to_string(),
        m.user_time_100ns.to_string(),
        opt_pct(s.cpu_lifetime_pct),
        opt_pct(s.cpu_kernel_pct),
        opt_pct(s.cpu_user_pct),
        m.io.read_ops.to_string(),
        m.io.write_ops.to_string(),
        m.io.other_ops.to_string(),
        m.io.read_bytes.to_string(),
        m.io.write_bytes.to_string(),
        m.io.other_bytes.to_string(),
        opt_bps(s.io_read_bps),
        opt_bps(s.io_write_bps),
        m.windows_visible.to_string(),
        m.windows_minimized.to_string(),
    ];
    fields.join(",")
}

fn opt<T: ToString>(v: &Option<T>) -> String {
    v.as_ref().map(|x| x.to_string()).unwrap_or_default()
}

fn opt_pct(v: Option<f64>) -> String {
    v.map(|x| format!("{x:.3}")).unwrap_or_default()
}

fn opt_bps(v: Option<f64>) -> String {
    v.map(|x| format!("{x:.1}")).unwrap_or_default()
}

/// RFC 4180 field escaping (commas, quotes and newlines force quoting).
pub fn csv_field(s: &str) -> String {
    if s.contains(',') || s.contains('"') || s.contains('\n') || s.contains('\r') {
        format!("\"{}\"", s.replace('"', "\"\""))
    } else {
        s.to_string()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::model::{IoCounters, ProcessIdentity, ProcessMetrics};

    fn sample() -> ProcessSample {
        ProcessSample {
            identity: ProcessIdentity {
                pid: 1,
                parent_pid: 0,
                creation_time_100ns: 123,
                name: "a,b.exe".into(),
                image_path: "%USERPROFILE%\\x.exe".into(),
            },
            metrics: ProcessMetrics {
                threads: 4,
                handles: None,
                gdi_objects: Some(10),
                user_objects: None,
                working_set_bytes: Some(4096),
                peak_working_set_bytes: Some(8192),
                private_bytes: Some(2048),
                kernel_time_100ns: 100,
                user_time_100ns: 50,
                io: IoCounters::default(),
                windows_visible: 1,
                windows_minimized: 0,
            },
            cpu_kernel_pct: None,
            cpu_user_pct: None,
            cpu_lifetime_pct: Some(12.3456),
            io_read_bps: Some(1024.0),
            io_write_bps: None,
        }
    }

    #[test]
    fn csv_field_escapes_specials() {
        assert_eq!(csv_field("plain"), "plain");
        assert_eq!(csv_field("a,b"), "\"a,b\"");
        assert_eq!(csv_field("say \"hi\""), "\"say \"\"hi\"\"\"");
        assert_eq!(csv_field("line\nbreak"), "\"line\nbreak\"");
    }

    #[test]
    fn csv_row_uses_empty_cells_for_missing_metrics() {
        let r = row(3, 1500, &sample());
        let cells: Vec<&str> = r.split(',').collect();
        // name is quoted so splitting on comma is safe for this fixture
        // except the name field itself: verify via targeted checks instead.
        assert!(r.starts_with("3,1500,1,0,123,"));
        assert!(
            r.contains("\"a,b.exe\",%USERPROFILE%\\x.exe,4,,10,,4096,8192,2048,100,50,12.346,,,")
        );
        assert!(r.ends_with("0,0,0,0,0,0,1024.0,,1,0"));
        assert!(cells.len() > 20);
    }

    #[test]
    fn json_report_shape() {
        let meta = Meta {
            tool: "NORT CoreX Profiler".into(),
            tool_version: "0.1.0".into(),
            os_version: "Windows test".into(),
            logical_cpus: 8,
            interval_ms: Some(1000),
            duration_sec: Some(10),
            self_pid: 42,
            paths_redacted: true,
        };
        let report = build_report(
            "watch",
            meta,
            vec![SampleBlock {
                index: 0,
                elapsed_ms: 0,
                collect_ms: 5,
                processes: vec![sample()],
            }],
        );
        let v = serde_json::to_value(&report).expect("serializable");
        assert_eq!(v["schema"], SCHEMA);
        assert_eq!(v["mode"], "watch");
        assert_eq!(v["meta"]["self_pid"], 42);
        assert_eq!(v["meta"]["paths_redacted"], true);
        assert!(v["samples"][0]["processes"][0]["cpu_kernel_pct"].is_null());
        assert_eq!(
            v["samples"][0]["processes"][0]["cpu_lifetime_pct"],
            serde_json::json!(12.3456)
        );
        assert_eq!(v["samples"][0]["collect_ms"], 5);
    }
}
