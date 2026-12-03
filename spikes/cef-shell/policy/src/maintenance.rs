//! M0049/FORTRESS SQLite singularity: bounded growth and safe compaction.
//! No durability guarantee is weakened; VACUUM only runs on an idle connection
//! with no open transaction. Synthetic profiles only.
use rusqlite::{Connection, OptionalExtension};
use serde::Serialize;
use std::path::Path;

/// Weekly automatic maintenance: bound history growth and reclaim free pages.
/// The work runs on the storage worker, never on the UI thread.
pub const AUTO_INTERVAL_SECS: i64 = 7 * 24 * 60 * 60;
pub const AUTO_KEEP_VISITS: i64 = 50_000;
pub const AUTO_MAX_BYTES: u64 = 64 * 1024 * 1024;

pub fn migrate(tx: &rusqlite::Transaction<'_>) -> rusqlite::Result<()> {
    tx.execute_batch(
        "CREATE TABLE maintenance_state(
            id INTEGER PRIMARY KEY CHECK(id=1),
            last_run INTEGER NOT NULL DEFAULT 0
         ) STRICT;
         PRAGMA user_version=9;",
    )
}

#[derive(Serialize)]
pub struct DbStats {
    pub page_count: i64,
    pub freelist_count: i64,
    pub page_size: i64,
    pub file_bytes: u64,
}

pub fn stats(db: &Connection, directory: &Path) -> rusqlite::Result<DbStats> {
    let page_count: i64 = db.pragma_query_value(None, "page_count", |r| r.get(0))?;
    let freelist_count: i64 = db.pragma_query_value(None, "freelist_count", |r| r.get(0))?;
    let page_size: i64 = db.pragma_query_value(None, "page_size", |r| r.get(0))?;
    let file_bytes = std::fs::metadata(directory.join("browser.sqlite3"))
        .map(|m| m.len())
        .unwrap_or(0);
    Ok(DbStats {
        page_count,
        freelist_count,
        page_size,
        file_bytes,
    })
}

/// Keep only the newest `keep_last` visits (ids are monotonic AUTOINCREMENT).
/// Returns rows deleted. A non-positive `keep_last` clears history.
pub fn prune_visits(db: &Connection, keep_last: i64) -> rusqlite::Result<usize> {
    if keep_last <= 0 {
        return db.execute("DELETE FROM visits", []);
    }
    let max_id: i64 = db.query_row("SELECT COALESCE(MAX(id),0) FROM visits", [], |r| r.get(0))?;
    let cutoff = max_id.saturating_sub(keep_last);
    if cutoff <= 0 {
        return Ok(0);
    }
    db.execute("DELETE FROM visits WHERE id <= ?1", [cutoff])
}

#[derive(Debug, PartialEq, Eq)]
pub struct AutoReport {
    pub ran: bool,
    pub pruned: usize,
    pub compacted: bool,
}

/// Runs at most once per interval. `now` comes from the caller so the policy is
/// testable; a clock that moved backwards simply runs maintenance again.
pub fn auto(db: &Connection, directory: &Path, now: i64) -> rusqlite::Result<AutoReport> {
    let last: i64 = db
        .query_row(
            "SELECT last_run FROM maintenance_state WHERE id=1",
            [],
            |r| r.get(0),
        )
        .optional()?
        .unwrap_or(0);
    if last > 0 && now >= last && now - last < AUTO_INTERVAL_SECS {
        return Ok(AutoReport {
            ran: false,
            pruned: 0,
            compacted: false,
        });
    }
    let pruned = prune_visits(db, AUTO_KEEP_VISITS)?;
    let compacted = compact_if_wasteful(db, directory, AUTO_MAX_BYTES)?;
    db.execute(
        "INSERT INTO maintenance_state(id,last_run) VALUES(1,?1)
         ON CONFLICT(id) DO UPDATE SET last_run=excluded.last_run",
        [now],
    )?;
    Ok(AutoReport {
        ran: true,
        pruned,
        compacted,
    })
}

/// Run VACUUM when the file is mostly free pages or very large. Skips when a
/// transaction is already open (VACUUM cannot run inside one).
pub fn compact_if_wasteful(
    db: &Connection,
    directory: &Path,
    max_bytes: u64,
) -> rusqlite::Result<bool> {
    if !db.is_autocommit() {
        return Ok(false);
    }
    let s = stats(db, directory)?;
    let wasteful = s.page_count > 0 && s.freelist_count * 4 > s.page_count;
    if !wasteful && s.file_bytes <= max_bytes {
        return Ok(false);
    }
    db.execute_batch("VACUUM")?;
    Ok(true)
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
                "nort-maint-{}-{stamp}-{}",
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

    /// Weekly maintenance runs on the worker; if the prune forces a full file
    /// rewrite on every profile above the keep window, that is a predictable
    /// stall for no size benefit (the freed pages are reused by later writes).
    #[test]
    fn weekly_maintenance_cost_on_a_large_profile() {
        let fixture = Fixture::new();
        let store = Store::open(&fixture.0).unwrap();
        store
            .0
            .execute_batch(
                "BEGIN;
                 WITH RECURSIVE n(i) AS (VALUES(1) UNION ALL SELECT i+1 FROM n WHERE i<100000)
                 INSERT INTO visits(url,title,host) SELECT
                   'https://example.com/visit/'||i,'Synthetic visit '||i,'example.com' FROM n;
                 COMMIT;",
            )
            .unwrap();
        let before = super::stats(&store.0, &fixture.0).unwrap();
        let prune = std::time::Instant::now();
        let pruned = super::prune_visits(&store.0, super::AUTO_KEEP_VISITS).unwrap();
        let prune_elapsed = prune.elapsed();
        let after = super::stats(&store.0, &fixture.0).unwrap();
        let compact = std::time::Instant::now();
        let compacted =
            super::compact_if_wasteful(&store.0, &fixture.0, super::AUTO_MAX_BYTES).unwrap();
        let compact_elapsed = compact.elapsed();
        println!(
            "maintenance: pruned {} rows in {:?} ({} -> {} bytes, freelist {}); compacted={} in {:?}",
            pruned,
            prune_elapsed,
            before.file_bytes,
            after.file_bytes,
            after.freelist_count,
            compacted,
            compact_elapsed
        );
    }

    #[test]
    fn url_lookup_uses_the_index_not_a_full_scan() {
        let fixture = Fixture::new();
        let store = Store::open(&fixture.0).unwrap();
        store.visit("https://example.com/a", "a").unwrap();
        let mut stmt = store
            .0
            .prepare("EXPLAIN QUERY PLAN SELECT id FROM visits WHERE url=?1")
            .unwrap();
        let mut plan = String::new();
        let mut rows = stmt.query(["https://example.com/a"]).unwrap();
        while let Some(row) = rows.next().unwrap() {
            plan.push_str(&row.get::<_, String>(3).unwrap());
            plan.push('\n');
        }
        assert!(plan.contains("idx_visits_url"), "plan was: {plan}");
        assert!(!plan.contains("SCAN visits"), "plan was: {plan}");
    }

    #[test]
    fn prune_keeps_only_the_newest_and_is_bounded() {
        let fixture = Fixture::new();
        let store = Store::open(&fixture.0).unwrap();
        for i in 0..50 {
            store
                .visit(&format!("https://example.com/{i}"), "v")
                .unwrap();
        }
        assert_eq!(prune_visits(&store.0, 10).unwrap(), 40);
        let rows = store.list(true, i64::MAX, "").unwrap();
        assert_eq!(rows.len(), 10);
        assert_eq!(rows[0].id, "50");
        assert_eq!(prune_visits(&store.0, 0).unwrap(), 10);
        assert!(store.list(true, i64::MAX, "").unwrap().is_empty());
    }

    #[test]
    fn automatic_maintenance_runs_once_per_interval() {
        let fixture = Fixture::new();
        let store = Store::open(&fixture.0).unwrap();
        for i in 0..40 {
            store
                .visit(&format!("https://example.com/{i}"), "v")
                .unwrap();
        }
        // First run is cheap on a small profile and records the timestamp.
        let first = auto(&store.0, &fixture.0, 1_000_000).unwrap();
        assert!(first.ran && first.pruned == 0 && !first.compacted);
        // A different `now` means the clock moved; the throttle still applies.
        let early = auto(&store.0, &fixture.0, 1_000_000 + 60).unwrap();
        assert_eq!(
            early,
            AutoReport {
                ran: false,
                pruned: 0,
                compacted: false
            }
        );
        let due = auto(&store.0, &fixture.0, 1_000_000 + AUTO_INTERVAL_SECS + 1).unwrap();
        assert!(due.ran && due.pruned == 0);
        // Backwards clock: run rather than silently skip for a week.
        assert!(auto(&store.0, &fixture.0, 5).unwrap().ran);
    }

    #[test]
    fn automatic_prune_keeps_the_newest_window() {
        let fixture = Fixture::new();
        let store = Store::open(&fixture.0).unwrap();
        store.0.execute_batch("BEGIN").unwrap();
        for i in 0..(AUTO_KEEP_VISITS + 25) {
            store
                .0
                .execute(
                    "INSERT INTO visits(url,title) VALUES('https://example.com/x','v')",
                    [],
                )
                .unwrap_or_else(|_| panic!("insert {i}"));
        }
        store.0.execute_batch("COMMIT").unwrap();
        let report = auto(&store.0, &fixture.0, 2_000_000).unwrap();
        assert!(report.ran && report.pruned == 25);
        let left: i64 = store
            .0
            .query_row("SELECT count(*) FROM visits", [], |r| r.get(0))
            .unwrap();
        assert_eq!(left, AUTO_KEEP_VISITS);
    }

    #[test]
    fn compaction_reclaims_freelist_after_mass_delete() {
        let fixture = Fixture::new();
        let store = Store::open(&fixture.0).unwrap();
        for i in 0..2000 {
            store
                .visit(&format!("https://example.com/{i}"), "v")
                .unwrap();
        }
        prune_visits(&store.0, 5).unwrap();
        let before = stats(&store.0, &fixture.0).unwrap();
        let compacted = compact_if_wasteful(&store.0, &fixture.0, u64::MAX).unwrap();
        assert!(compacted);
        let after = stats(&store.0, &fixture.0).unwrap();
        assert!(after.freelist_count < before.freelist_count);
        assert!(after.file_bytes <= before.file_bytes);
    }
}
