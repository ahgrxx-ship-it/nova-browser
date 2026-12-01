//! Shared data model: identities, metrics and pure computation helpers.
//!
//! Everything in this module is platform independent so the laboratory can
//! unit-test the arithmetic that turns cumulative Windows counters into the
//! numbers reported by the profiler.

use serde::{Deserialize, Serialize};
use std::time::{SystemTime, UNIX_EPOCH};

/// Stable identity for a process across samples.
///
/// Windows reuses PIDs, so every key in this laboratory pairs the PID with the
/// process creation time before treating two observations as the same process.
#[derive(Debug, Clone, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub struct ProcessIdentity {
    pub pid: u32,
    pub parent_pid: u32,
    /// Raw FILETIME value (100 ns ticks since 1601-01-01). 0 = unknown
    /// (the process could not be opened, e.g. protected system processes).
    pub creation_time_100ns: u64,
    pub name: String,
    /// Executable path with user profile roots redacted (see [`redact_path`]).
    pub image_path: String,
}

/// Cumulative I/O counters as reported by Windows.
#[derive(Debug, Clone, Copy, Default, PartialEq, Eq, Serialize, Deserialize)]
pub struct IoCounters {
    pub read_ops: u64,
    pub write_ops: u64,
    pub other_ops: u64,
    pub read_bytes: u64,
    pub write_bytes: u64,
    pub other_bytes: u64,
}

impl IoCounters {
    /// Element-wise delta that never underflows when a counter resets.
    pub fn saturating_delta(self, older: Self) -> Self {
        Self {
            read_ops: self.read_ops.saturating_sub(older.read_ops),
            write_ops: self.write_ops.saturating_sub(older.write_ops),
            other_ops: self.other_ops.saturating_sub(older.other_ops),
            read_bytes: self.read_bytes.saturating_sub(older.read_bytes),
            write_bytes: self.write_bytes.saturating_sub(older.write_bytes),
            other_bytes: self.other_bytes.saturating_sub(older.other_bytes),
        }
    }
}

/// Point-in-time metrics for one process. `None` means "not measurable for
/// this process with the access rights available", never a fabricated zero.
#[derive(Debug, Clone, Default, PartialEq, Serialize, Deserialize)]
pub struct ProcessMetrics {
    pub threads: u32,
    pub handles: Option<u32>,
    pub gdi_objects: Option<u32>,
    pub user_objects: Option<u32>,
    pub working_set_bytes: Option<u64>,
    pub peak_working_set_bytes: Option<u64>,
    pub private_bytes: Option<u64>,
    /// Cumulative kernel + user time in 100 ns ticks.
    pub kernel_time_100ns: u64,
    pub user_time_100ns: u64,
    pub io: IoCounters,
    /// Top-level visible windows owned by the process (0 when window
    /// enumeration is disabled).
    pub windows_visible: u32,
    /// Subset of [`Self::windows_visible`] that is currently minimized.
    pub windows_minimized: u32,
}

/// One process observation, optionally with interval rates.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct ProcessSample {
    pub identity: ProcessIdentity,
    pub metrics: ProcessMetrics,
    /// CPU share of total system capacity during the last sample interval.
    /// `None` for the first sample or for processes that appeared mid-run.
    pub cpu_kernel_pct: Option<f64>,
    pub cpu_user_pct: Option<f64>,
    /// Average CPU share of total capacity since process creation.
    pub cpu_lifetime_pct: Option<f64>,
    pub io_read_bps: Option<f64>,
    pub io_write_bps: Option<f64>,
}

/// Converts a cumulative CPU delta into a percentage of total system capacity.
///
/// `wall_100ns` is the observed wall time in 100 ns ticks. Dividing by the
/// logical CPU count yields Task-Manager-style "% of all capacity", where one
/// fully busy core reads `100 / logical_cpus` percent.
pub fn cpu_pct(delta_100ns: u64, wall_100ns: u64, logical_cpus: u32) -> f64 {
    if wall_100ns == 0 || logical_cpus == 0 {
        return 0.0;
    }
    (delta_100ns as f64) * 100.0 / ((wall_100ns as f64) * (logical_cpus as f64))
}

/// Average CPU share since creation, or `None` when the creation time is
/// unknown or in the future (clock skew / inaccessible process).
pub fn lifetime_cpu_pct(
    kernel_100ns: u64,
    user_100ns: u64,
    creation_100ns: u64,
    now_100ns: u64,
    logical_cpus: u32,
) -> Option<f64> {
    if creation_100ns == 0 || now_100ns <= creation_100ns {
        return None;
    }
    Some(cpu_pct(
        kernel_100ns.saturating_add(user_100ns),
        now_100ns - creation_100ns,
        logical_cpus,
    ))
}

/// Current time as a raw FILETIME value (100 ns ticks since 1601-01-01).
///
/// Derived from `SystemTime` so the profiler does not need another Win32 call
/// just to compute lifetimes.
pub fn now_filetime() -> u64 {
    /// Seconds between 1601-01-01 and 1970-01-01, expressed in 100 ns ticks.
    const FILETIME_UNIX_EPOCH_100NS: u128 = 116_444_736_000_000_000;
    let since_unix = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_nanos())
        .unwrap_or(0);
    ((since_unix / 100) + FILETIME_UNIX_EPOCH_100NS) as u64
}

/// Process selection for the CLI. Empty filters select everything; when both
/// kinds of criteria are present a process matches if *any* criterion matches.
#[derive(Debug, Clone, Default)]
pub struct Filter {
    pids: Vec<u32>,
    names_lower: Vec<String>,
}

impl Filter {
    pub fn new(pids: Vec<u32>, names: Vec<String>) -> Self {
        Self {
            pids,
            names_lower: names.into_iter().map(|n| n.to_lowercase()).collect(),
        }
    }

    pub fn is_empty(&self) -> bool {
        self.pids.is_empty() && self.names_lower.is_empty()
    }

    pub fn matches(&self, id: &ProcessIdentity) -> bool {
        if self.is_empty() {
            return true;
        }
        if self.pids.iter().any(|p| *p == id.pid) {
            return true;
        }
        let name = id.name.to_lowercase();
        self.names_lower.iter().any(|n| name.contains(n))
    }
}

/// Replaces user profile roots with stable placeholders so committed evidence
/// never leaks the Windows account name. Roots are checked longest-first and
/// must end on a path boundary (`C:\Users\AdminX` does not match `C:\Users\Admin`).
pub fn redact_path(path: &str) -> String {
    let mut roots: Vec<(String, String)> = Vec::new();
    for (var, placeholder) in [
        ("LOCALAPPDATA", "%LOCALAPPDATA%"),
        ("APPDATA", "%APPDATA%"),
        ("USERPROFILE", "%USERPROFILE%"),
    ] {
        if let Ok(value) = std::env::var(var) {
            if !value.is_empty() {
                roots.push((value, placeholder.to_string()));
            }
        }
    }
    redact_path_with(path, &roots)
}

/// [`redact_path`] with explicit roots (testable without touching process
/// environment variables).
pub fn redact_path_with(path: &str, roots: &[(String, String)]) -> String {
    for (root, placeholder) in roots {
        let trimmed = root.trim_end_matches(['\\', '/']);
        if trimmed.is_empty() {
            continue;
        }
        let Some(prefix) = path.get(..trimmed.len()) else {
            continue;
        };
        if !prefix.eq_ignore_ascii_case(trimmed) {
            continue;
        }
        let rest = &path[trimmed.len()..];
        if rest.is_empty() || rest.starts_with('\\') || rest.starts_with('/') {
            return format!("{placeholder}{rest}");
        }
    }
    path.to_string()
}

#[cfg(test)]
mod tests {
    use super::*;

    fn id(pid: u32, parent: u32, creation: u64, name: &str) -> ProcessIdentity {
        ProcessIdentity {
            pid,
            parent_pid: parent,
            creation_time_100ns: creation,
            name: name.to_string(),
            image_path: String::new(),
        }
    }

    #[test]
    fn cpu_pct_is_share_of_total_capacity() {
        // One full second of work on 2 logical CPUs = 50% of capacity.
        assert!((cpu_pct(10_000_000, 10_000_000, 2) - 50.0).abs() < f64::EPSILON);
        // Half a second on 4 CPUs = 12.5%.
        assert!((cpu_pct(5_000_000, 10_000_000, 4) - 12.5).abs() < f64::EPSILON);
        // Degenerate inputs never divide by zero.
        assert_eq!(cpu_pct(1_000, 0, 4), 0.0);
        assert_eq!(cpu_pct(1_000, 10_000, 0), 0.0);
    }

    #[test]
    fn lifetime_cpu_requires_known_creation() {
        let now = 20_000_000u64;
        assert_eq!(lifetime_cpu_pct(1_000, 1_000, 0, now, 4), None);
        assert_eq!(lifetime_cpu_pct(1_000, 1_000, now, now, 4), None);
        let pct = lifetime_cpu_pct(5_000_000, 0, 10_000_000, 20_000_000, 2).unwrap();
        assert!((pct - 25.0).abs() < f64::EPSILON);
    }

    #[test]
    fn now_filetime_is_in_the_current_era() {
        // Year 2000 in FILETIME ticks is 119 600 064 000 000 000.
        assert!(now_filetime() > 119_600_064_000_000_000);
    }

    #[test]
    fn io_delta_never_underflows() {
        let newer = IoCounters {
            read_bytes: 100,
            ..Default::default()
        };
        let older = IoCounters {
            read_bytes: 500,
            ..Default::default()
        };
        assert_eq!(newer.saturating_delta(older).read_bytes, 0);
        assert_eq!(older.saturating_delta(newer).read_bytes, 400);
    }

    #[test]
    fn filter_semantics() {
        let f = Filter::new(vec![], vec![]);
        assert!(f.is_empty());
        assert!(f.matches(&id(1, 0, 1, "chrome.exe")));

        let by_pid = Filter::new(vec![42], vec![]);
        assert!(by_pid.matches(&id(42, 0, 1, "any.exe")));
        assert!(!by_pid.matches(&id(43, 0, 1, "any.exe")));

        let by_name = Filter::new(vec![], vec!["CHROME".into()]);
        assert!(by_name.matches(&id(7, 0, 1, "chrome.exe")));
        assert!(!by_name.matches(&id(7, 0, 1, "firefox.exe")));

        // Mixed criteria are OR.
        let mixed = Filter::new(vec![42], vec!["firefox".into()]);
        assert!(mixed.matches(&id(42, 0, 1, "x.exe")));
        assert!(mixed.matches(&id(7, 0, 1, "firefox.exe")));
        assert!(!mixed.matches(&id(8, 0, 1, "x.exe")));
    }

    #[test]
    fn redact_replaces_profile_roots_only_on_boundary() {
        let roots = vec![(
            "C:\\Users\\TestAcc".to_string(),
            "%USERPROFILE%".to_string(),
        )];
        assert_eq!(
            redact_path_with("C:\\Users\\TestAcc\\a\\b.exe", &roots),
            "%USERPROFILE%\\a\\b.exe"
        );
        assert_eq!(
            redact_path_with("C:\\Users\\TestAcc", &roots),
            "%USERPROFILE%"
        );
        // Different account with a longer name must not match.
        assert_eq!(
            redact_path_with("C:\\Users\\TestAccX\\b.exe", &roots),
            "C:\\Users\\TestAccX\\b.exe"
        );
        // Unrelated paths pass through.
        assert_eq!(
            redact_path_with("C:\\Windows\\notepad.exe", &roots),
            "C:\\Windows\\notepad.exe"
        );
    }

    #[test]
    fn redact_prefers_localappdata_over_userprofile() {
        let roots = vec![
            (
                "C:\\Users\\TestAcc\\AppData\\Local".to_string(),
                "%LOCALAPPDATA%".to_string(),
            ),
            (
                "C:\\Users\\TestAcc".to_string(),
                "%USERPROFILE%".to_string(),
            ),
        ];
        assert_eq!(
            redact_path_with("C:\\Users\\TestAcc\\AppData\\Local\\NORT\\x.db", &roots),
            "%LOCALAPPDATA%\\NORT\\x.db"
        );
    }
}
