//! Per-origin zoom persistence. CEF keeps a zoom level per origin for the
//! session only; the store keeps the chosen level per host so a restart does not
//! forget it. A reset removes the row instead of writing zero, keeping the table
//! proportional to sites the user actually customized.
use rusqlite::{params, Connection, OptionalExtension};

pub const MIN: f64 = -5.0;
pub const MAX: f64 = 5.0;

pub fn migrate(tx: &rusqlite::Transaction<'_>) -> rusqlite::Result<()> {
    tx.execute_batch(
        "CREATE TABLE zoom_levels(
            host TEXT PRIMARY KEY,
            level REAL NOT NULL CHECK(level BETWEEN -5.0 AND 5.0),
            updated_at INTEGER NOT NULL DEFAULT (unixepoch())
         ) STRICT;
         PRAGMA user_version=7;",
    )
}

pub fn get(db: &Connection, host: &str) -> rusqlite::Result<Option<f64>> {
    let host = crate::privacy::normalize_host(host)?;
    db.query_row(
        "SELECT level FROM zoom_levels WHERE host=?1",
        [&host],
        |r| r.get(0),
    )
    .optional()
}

/// Validate the level CEF reports, then persist it. A level of exactly zero is
/// the reset state and deletes the row.
pub fn set(db: &Connection, host: &str, level: f64) -> rusqlite::Result<f64> {
    let host = crate::privacy::normalize_host(host)?;
    if !level.is_finite() || !(MIN..=MAX).contains(&level) {
        return Err(rusqlite::Error::InvalidQuery);
    }
    if level == 0.0 {
        db.execute("DELETE FROM zoom_levels WHERE host=?1", [&host])?;
        return Ok(0.0);
    }
    db.execute(
        "INSERT INTO zoom_levels(host,level,updated_at) VALUES(?1,?2,unixepoch())
         ON CONFLICT(host) DO UPDATE SET level=excluded.level, updated_at=excluded.updated_at",
        params![host, level],
    )?;
    Ok(level)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::storage::Store;
    use std::sync::atomic::{AtomicU32, Ordering};
    use std::time::{SystemTime, UNIX_EPOCH};

    static NEXT: AtomicU32 = AtomicU32::new(0);
    struct Fixture(std::path::PathBuf);
    impl Fixture {
        fn new() -> Self {
            let stamp = SystemTime::now()
                .duration_since(UNIX_EPOCH)
                .unwrap()
                .as_nanos();
            let path = std::env::temp_dir().join(format!(
                "nort-zoom-{}-{stamp}-{}",
                std::process::id(),
                NEXT.fetch_add(1, Ordering::Relaxed)
            ));
            std::fs::create_dir(&path).unwrap();
            Self(path)
        }
    }
    impl Drop for Fixture {
        fn drop(&mut self) {
            let _ = std::fs::remove_dir_all(&self.0);
        }
    }

    #[test]
    fn levels_round_trip_per_host_and_reset_deletes_the_row() {
        let fixture = Fixture::new();
        {
            let store = Store::open(&fixture.0).unwrap();
            assert_eq!(get(&store.0, "example.com").unwrap(), None);
            assert_eq!(set(&store.0, "Example.COM", 1.5).unwrap(), 1.5);
            assert_eq!(get(&store.0, "example.com").unwrap(), Some(1.5));
            assert_eq!(get(&store.0, "other.example").unwrap(), None);
            assert!(set(&store.0, "example.com", 9.0).is_err());
            assert!(set(&store.0, "example.com", f64::NAN).is_err());
            assert!(set(&store.0, "bad host", 1.0).is_err());
        }
        // Reopening the profile keeps the level and accepts the new schema.
        let reopened = Store::open(&fixture.0).unwrap();
        assert_eq!(get(&reopened.0, "example.com").unwrap(), Some(1.5));
        set(&reopened.0, "example.com", 0.0).unwrap();
        assert_eq!(get(&reopened.0, "example.com").unwrap(), None);
        let rows: i64 = reopened
            .0
            .query_row("SELECT COUNT(*) FROM zoom_levels", [], |r| r.get(0))
            .unwrap();
        assert_eq!(rows, 0);
    }
}
