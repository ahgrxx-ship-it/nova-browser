//! Deterministic policies. No renderer is killed, frozen or trimmed here.
#[no_mangle]
pub extern "C" fn nort_feather_restore_deferred(index: usize, active: usize, total: usize) -> bool {
    total > 0 && total <= 64 && index < total && active < total && index != active
}

/// Modes: balanced=0, memory=1, fluent=2. Sampling is never a working-set trim.
#[no_mangle]
pub extern "C" fn nort_feather_sample_seconds(
    mode: u32,
    total: u64,
    available: u64,
    panel: bool,
) -> u32 {
    if panel || (total > 0 && available < total / 10) {
        return 5;
    }
    match mode {
        1 if total <= 8 * 1024 * 1024 * 1024 => 10,
        2 => 30,
        _ => 15,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn restores_only_the_selected_slot_in_five_ten_and_twenty() {
        for count in [5, 10, 20] {
            for active in 0..count {
                assert_eq!(
                    (0..count)
                        .filter(|&i| !nort_feather_restore_deferred(i, active, count))
                        .count(),
                    1
                );
                assert!(!nort_feather_restore_deferred(active, active, count));
            }
        }
    }
    #[test]
    fn invalid_restore_inputs_never_defer_arbitrary_data() {
        for (i, a, n) in [(0, 0, 0), (0, 0, 65), (4, 0, 4), (0, 4, 4)] {
            assert!(!nort_feather_restore_deferred(i, a, n));
        }
    }
    #[test]
    fn pressure_and_open_panel_take_precedence_over_mode() {
        for mode in 0..3 {
            assert_eq!(
                nort_feather_sample_seconds(mode, 4 << 30, 100 << 20, false),
                5
            );
            assert_eq!(
                nort_feather_sample_seconds(mode, 16 << 30, 8 << 30, true),
                5
            );
        }
        assert_eq!(nort_feather_sample_seconds(1, 4 << 30, 2 << 30, false), 10);
        assert_eq!(nort_feather_sample_seconds(2, 16 << 30, 8 << 30, false), 30);
        assert_eq!(nort_feather_sample_seconds(99, 0, 0, false), 15);
    }
}

use rusqlite::Connection;
use serde::{Deserialize, Serialize};

#[derive(Default, Serialize, Deserialize)]
pub struct Options {
    pub mode: u32,
    pub excluded: Vec<String>,
    #[serde(default)]
    pub game_sense: bool,
}
impl Options {
    fn valid(&self) -> bool {
        self.mode <= 2
            && self.excluded.len() <= 32
            && self.excluded.iter().all(|host| {
                !host.is_empty()
                    && host.len() <= 253
                    && host.split('.').all(|label| {
                        !label.is_empty()
                            && label.len() <= 63
                            && !label.starts_with('-')
                            && !label.ends_with('-')
                            && label
                                .bytes()
                                .all(|b| b.is_ascii_lowercase() || b.is_ascii_digit() || b == b'-')
                    })
            })
    }
}
pub fn migrate(db: &Connection) -> rusqlite::Result<()> {
    db.execute_batch("CREATE TABLE feather_options(id INTEGER PRIMARY KEY CHECK(id=1),payload TEXT NOT NULL) STRICT; PRAGMA user_version=5;")
}
pub fn request(db: &Connection, payload: &str) -> rusqlite::Result<serde_json::Value> {
    use rusqlite::OptionalExtension;
    let input: serde_json::Value =
        serde_json::from_str(payload).map_err(|_| rusqlite::Error::InvalidQuery)?;
    let options = match input["action"].as_str() {
        Some("read") => {
            let saved: Option<String> = db
                .query_row("SELECT payload FROM feather_options WHERE id=1", [], |r| {
                    r.get(0)
                })
                .optional()?;
            match saved {
                Some(s) => serde_json::from_str::<Options>(&s)
                    .map_err(|_| rusqlite::Error::InvalidQuery)?,
                None => Options::default(),
            }
        }
        Some("save") => {
            let mut options: Options = serde_json::from_value(input["options"].clone())
                .map_err(|_| rusqlite::Error::InvalidQuery)?;
            if !options.valid() {
                return Err(rusqlite::Error::InvalidQuery);
            }
            options.excluded.sort();
            options.excluded.dedup();
            let text =
                serde_json::to_string(&options).map_err(|_| rusqlite::Error::InvalidQuery)?;
            db.execute("INSERT INTO feather_options VALUES(1,?1) ON CONFLICT(id) DO UPDATE SET payload=excluded.payload",[text])?;
            options
        }
        _ => return Err(rusqlite::Error::InvalidQuery),
    };
    if !options.valid() {
        return Err(rusqlite::Error::InvalidQuery);
    }
    Ok(serde_json::json!(options))
}
#[no_mangle]
pub extern "C" fn nort_feather_can_warm(mode: u32, total: u64, available: u64) -> bool {
    let headroom = total > 0 && available > total / 8 && available > 512 * 1024 * 1024;
    headroom
        && (mode == 2 || (mode == 0 && total >= 12 * 1024 * 1024 * 1024 && available > total / 2))
}
#[cfg(test)]
mod option_tests {
    use super::*;
    #[test]
    fn options_persist_and_invalid_data_does_not_replace_them() {
        let db = Connection::open_in_memory().unwrap();
        migrate(&db).unwrap();
        let first = request(
            &db,
            r#"{"action":"save","options":{"mode":1,"excluded":["docs.google.com"]}}"#,
        )
        .unwrap();
        assert_eq!(request(&db, r#"{"action":"read"}"#).unwrap(), first);
        for host in ["https://example.com", "a@b", "../", "x\n", "-bad", "a..b"] {
            let p = serde_json::json!({"action":"save","options":{"mode":1,"excluded":[host]}})
                .to_string();
            assert!(request(&db, &p).is_err());
        }
        assert_eq!(request(&db, r#"{"action":"read"}"#).unwrap(), first);
        assert!(!nort_feather_can_warm(2, 4 << 30, 100 << 20));
        assert!(!nort_feather_can_warm(0, 8 << 30, 4 << 30));
        assert!(nort_feather_can_warm(2, 8 << 30, 4 << 30));
        assert!(nort_feather_can_warm(0, 16 << 30, 12 << 30));
        assert!(!nort_feather_can_warm(1, 16 << 30, 12 << 30));
    }
}

/// 0 normal, 1 constrained, 2 critical, 3 unknown. Separate exit thresholds
/// prevent oscillation; bad counters never authorize speculative work.
#[no_mangle]
pub extern "C" fn nort_feather_pressure(previous: u32, total: u64, available: u64) -> u32 {
    if total == 0 || available > total {
        return 3;
    }
    let percent = (available as u128 * 100 / total as u128) as u32;
    if percent < 8 || available < 256 * 1024 * 1024 {
        return 2;
    }
    if previous == 2 && (percent < 12 || available < 512 * 1024 * 1024) {
        return 2;
    }
    if percent < 15 || ((previous == 1 || previous == 2) && percent < 22) {
        return 1;
    }
    0
}

/// Veto flags: active, pending, navigating, transfer, exclusion, closing,
/// beforeunload protection, pinned, restoring. Bit 10 is one-shot consent.
/// No caller receives automatic permission for activity of unknown safety.
#[no_mangle]
pub extern "C" fn nort_feather_manual_block(flags: u32, idle_ms: u64) -> u32 {
    if flags & !0x5ff != 0 {
        return 10;
    }
    for (mask, reason) in [
        (1, 1),
        (2, 2),
        (4 | 256, 3),
        (8, 4),
        (16, 5),
        (32, 6),
        (64, 7),
        (128, 8),
    ] {
        if flags & mask != 0 {
            return reason;
        }
    }
    if idle_ms < 30_000 {
        return 9;
    }
    if flags & 1024 == 0 {
        return 10;
    }
    0
}

#[no_mangle]
pub extern "C" fn nort_feather_observation_seconds(
    mode: u32,
    total: u64,
    available: u64,
    panel: bool,
    game: bool,
    pressure: u32,
    idle: bool,
) -> u32 {
    if panel || pressure == 2 {
        return 5;
    }
    if pressure == 1 {
        return 10;
    }
    if game {
        return 60;
    }
    // No consumer is reading the sample while the window is idle and the panel
    // is closed: restore decisions recheck live memory, so a longer interval is
    // safe and removes avoidable wakeups on modest hardware.
    if idle && pressure == 0 {
        return 30;
    }
    nort_feather_sample_seconds(mode, total, available, false)
}

#[cfg(test)]
mod lifecycle_tests {
    use super::*;
    #[test]
    fn hysteresis_has_distinct_entry_and_exit_thresholds() {
        let total = 1000 << 20;
        assert_eq!(nort_feather_pressure(0, total, 70 << 20), 2);
        assert_eq!(nort_feather_pressure(2, total, 110 << 20), 2);
        assert_eq!(nort_feather_pressure(2, total, 600 << 20), 0);
        let total = 8u64 << 30;
        assert_eq!(nort_feather_pressure(0, total, total * 14 / 100), 1);
        assert_eq!(nort_feather_pressure(1, total, total * 18 / 100), 1);
        assert_eq!(nort_feather_pressure(1, total, total * 23 / 100), 0);
        assert_eq!(nort_feather_pressure(0, 0, 0), 3);
    }
    #[test]
    fn consent_never_overrides_known_work_or_recent_interaction() {
        assert_eq!(nort_feather_manual_block(0, 300_000), 10);
        assert_eq!(nort_feather_manual_block(1024, 30_000), 0);
        assert_eq!(nort_feather_manual_block(1024, 29_999), 9);
        for bit in 0..9 {
            assert_ne!(nort_feather_manual_block(1024 | (1 << bit), 300_000), 0);
        }
        assert_ne!(nort_feather_manual_block(1 << 31, 300_000), 0);
    }
    #[test]
    fn game_mode_reduces_observer_work_but_respects_pressure_and_panel() {
        assert_eq!(
            nort_feather_observation_seconds(0, 8 << 30, 4 << 30, false, true, 0, false),
            60
        );
        assert_eq!(
            nort_feather_observation_seconds(0, 8 << 30, 4 << 30, true, true, 0, false),
            5
        );
        assert_eq!(
            nort_feather_observation_seconds(0, 8 << 30, 100 << 20, false, true, 2, false),
            5
        );
        assert_eq!(
            nort_feather_observation_seconds(0, 8 << 30, 1 << 30, false, true, 1, false),
            10
        );
    }
    #[test]
    fn idle_backoff_only_when_no_consumer_and_no_pressure() {
        // Idle + closed panel + normal pressure backs off to 30 s.
        assert_eq!(
            nort_feather_observation_seconds(0, 16 << 30, 8 << 30, false, false, 0, true),
            30
        );
        // Active window keeps the normal cadence.
        assert_eq!(
            nort_feather_observation_seconds(0, 16 << 30, 8 << 30, false, false, 0, false),
            15
        );
        // Pressure or open panel always wins over the idle backoff.
        assert_eq!(
            nort_feather_observation_seconds(0, 16 << 30, 100 << 20, false, false, 1, true),
            10
        );
        assert_eq!(
            nort_feather_observation_seconds(0, 16 << 30, 100 << 20, true, false, 0, true),
            5
        );
    }
}
