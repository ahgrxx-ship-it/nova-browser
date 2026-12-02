//! M0049/FORTRESS SQLite singularity: bounded growth and safe compaction.
//! No durability guarantee is weakened; VACUUM only runs on an idle connection
//! with no open transaction. Synthetic profiles only.
use rusqlite::{Connection, OptionalExtension};
use serde::Serialize;
use std::path::Path;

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
        return db.execute("DELETE FROM visits", []).map(|n| n);
    }
    let max_id: i64 = db.query_row("SELECT COALESCE(MAX(id),0) FROM visits", [], |r| r.get(0))?;
    let cutoff = max_id.saturating_sub(keep_last);
    if cutoff <= 0 {
        return Ok(0);
    }
    db.execute("DELETE FROM visits WHERE id <= ?1", [cutoff])
}

/// Run VACUUM when the file is mostly free pages or very large. Skips when a
/// transaction is already open (VACUUM cannot run inside one).
pub fn compact_if_wasteful(
    db: &Connection,
    directory: &Path,
    max_bytes: u64,
) -> rusqlite::Result<bool> {
    if db.is_autocommit() == false {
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

/// Full integrity check (slower than quick_check). Returns true when the
/// database is structurally sound. Used by diagnostics, not the hot open path.
pub fn integrity_check(db: &Connection) -> rusqlite::Result<bool> {
    let result: String = db.pragma_query_value(None, "integrity_check", |r| r.get(0))?;
    Ok(result.eq_ignore_ascii_case("ok"))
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

    #[test]
    fn uncommitted_write_is_lost_and_committed_data_is_durable() {
        let fixture = Fixture::new();
        {
            let mut store = Store::open(&fixture.0).unwrap();
            store
                .visit("https://example.com/committed", "kept")
                .unwrap();
            // Simulate a crash mid-write: open a transaction, write, then drop
            // the connection without committing.
            let tx = store
                .0
                .transaction_with_behavior(rusqlite::TransactionBehavior::Immediate)
                .unwrap();
            tx.execute(
                "INSERT INTO visits(url,title) VALUES('https://example.com/lost','x')",
                [],
            )
            .unwrap();
            drop(tx);
        }
        let reopened = Store::open(&fixture.0).unwrap();
        let urls: Vec<String> = {
            let mut stmt = reopened.0.prepare("SELECT url FROM visits").unwrap();
            let rows = stmt.query_map([], |r| r.get::<_, String>(0)).unwrap();
            rows.collect::<rusqlite::Result<_>>().unwrap()
        };
        assert_eq!(urls, vec!["https://example.com/committed"]);
        assert!(integrity_check(&reopened.0).unwrap());
    }

    #[test]
    fn integrity_check_detects_structural_corruption() {
        let fixture = Fixture::new();
        let store = Store::open(&fixture.0).unwrap();
        store.visit("https://example.com/", "ok").unwrap();
        assert!(integrity_check(&store.0).unwrap());
        drop(store);
        // Overwrite the header to simulate on-disk corruption.
        let db = fixture.0.join("browser.sqlite3");
        let mut bytes = std::fs::read(&db).unwrap();
        for b in &mut bytes[..16] {
            *b = 0xff;
        }
        std::fs::write(&db, bytes).unwrap();
        // A damaged header may make open fail outright, or open and report a
        // non-ok integrity_check. Either outcome counts as detected corruption.
        match rusqlite::Connection::open(&db) {
            Ok(broken) => assert!(!integrity_check(&broken).unwrap_or(false)),
            Err(_) => {}
        }
    }
}
