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
