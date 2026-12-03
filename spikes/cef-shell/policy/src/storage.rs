use rusqlite::{params, Connection, OpenFlags};
use serde::Serialize;
use std::{fs, path::Path, time::Duration};

pub const PAGE_SIZE: usize = 12;
const STATEMENT_CACHE_CAPACITY: usize = 16;

pub struct Store(pub(crate) Connection);

#[derive(Serialize)]
pub struct Row {
    pub(crate) id: String,
    url: String,
    title: String,
    date: String,
    folder: String,
}

pub fn web_address(input: &str) -> bool {
    crate::urls::persistable(input)
}

pub fn safe_title(title: &str) -> String {
    title
        .chars()
        .filter(|c| {
            !c.is_control() && !matches!(*c, '\u{202a}'..='\u{202e}' | '\u{2066}'..='\u{2069}')
        })
        .take(240)
        .collect()
}

impl Store {
    pub fn open(directory: &Path) -> rusqlite::Result<Self> {
        if !directory.is_absolute() {
            return Err(rusqlite::Error::InvalidPath(directory.to_path_buf()));
        }
        fs::create_dir_all(directory)
            .map_err(|_| rusqlite::Error::InvalidPath(directory.to_path_buf()))?;
        let mut db = Connection::open_with_flags(
            directory.join("browser.sqlite3"),
            OpenFlags::SQLITE_OPEN_READ_WRITE
                | OpenFlags::SQLITE_OPEN_CREATE
                | OpenFlags::SQLITE_OPEN_NO_MUTEX,
        )?;
        db.busy_timeout(Duration::from_millis(250))?;
        db.set_prepared_statement_cache_capacity(STATEMENT_CACHE_CAPACITY);
        // M0027/FORTRESS: crash-safe journaling and strict integrity. WAL keeps a
        // committed transaction durable across an unexpected close (the worker owns
        // the only connection, so NO_MUTEX stays sound); FULL synchronous forces a
        // real fsync per commit; foreign keys are enforced; a quick_check gate
        // rejects a damaged profile instead of silently serving corrupt rows.
        db.execute_batch(
            "PRAGMA journal_mode=WAL;
             PRAGMA synchronous=FULL;
             PRAGMA foreign_keys=ON;
             PRAGMA trusted_schema=OFF;
             PRAGMA secure_delete=ON;",
        )?;
        let integrity: String = db.pragma_query_value(None, "quick_check", |row| row.get(0))?;
        if integrity != "ok" {
            return Err(rusqlite::Error::InvalidQuery);
        }
        let tx = db.transaction_with_behavior(rusqlite::TransactionBehavior::Immediate)?;
        let version: i32 = tx.pragma_query_value(None, "user_version", |row| row.get(0))?;
        match version {
            0 => tx.execute_batch(
                "CREATE TABLE bookmarks (
                    id INTEGER PRIMARY KEY AUTOINCREMENT,
                    url TEXT NOT NULL UNIQUE, title TEXT NOT NULL,
                    created_at INTEGER NOT NULL DEFAULT (unixepoch())
                 ) STRICT;
                 CREATE TABLE visits (
                    id INTEGER PRIMARY KEY AUTOINCREMENT,
                    url TEXT NOT NULL, title TEXT NOT NULL,
                    created_at INTEGER NOT NULL DEFAULT (unixepoch())
                 ) STRICT;
                 PRAGMA user_version=1;",
            )?,
            1..=10 => (),
            _ => return Err(rusqlite::Error::InvalidQuery),
        }
        if version < 2 {
            crate::sessions::migrate(&tx)?;
        }
        if version < 3 {
            tx.execute_batch("ALTER TABLE bookmarks ADD COLUMN folder TEXT NOT NULL DEFAULT '[]'; PRAGMA user_version=3;")?;
        }
        if version < 4 {
            crate::downloads::migrate(&tx)?;
        }
        if version < 5 {
            crate::feather::migrate(&tx)?;
        }
        if version < 6 {
            crate::privacy::migrate(&tx)?;
            // M0027/FORTRESS: index for the frequent url lookup. `bookmarks.url`
            // is already UNIQUE; history/suggest read visits by descending id
            // (the primary key). A minimal profile may predate the visits table,
            // so only index when it exists.
            let has_visits: bool = tx.query_row(
                "SELECT EXISTS(SELECT 1 FROM sqlite_master WHERE type='table' AND name='visits')",
                [],
                |r| r.get(0),
            )?;
            if has_visits {
                tx.execute_batch("CREATE INDEX IF NOT EXISTS idx_visits_url ON visits(url);")?;
            }
            tx.execute_batch("PRAGMA user_version=6;")?;
        }
        if version < 7 {
            crate::zoom::migrate(&tx)?;
        }
        if version < 8 {
            crate::downloads::migrate_origin(&tx)?;
        }
        if version < 9 {
            crate::maintenance::migrate(&tx)?;
        }
        if version < 10 {
            crate::privacy::migrate_hosts(&tx)?;
        }
        tx.commit()?;
        Ok(Self(db))
    }

    pub fn bookmarked(&self, url: &str) -> rusqlite::Result<bool> {
        self.0
            .prepare_cached("SELECT EXISTS(SELECT 1 FROM bookmarks WHERE url = ?1)")?
            .query_row([url], |r| r.get(0))
    }

    #[cfg(test)]
    pub(crate) fn bookmark(&self, url: &str, title: &str) -> rusqlite::Result<()> {
        self.0.execute(
            "INSERT INTO bookmarks(url, title, host) VALUES (?1, ?2, ?3)
             ON CONFLICT(url) DO NOTHING",
            params![url, title, crate::privacy::host_of(url).unwrap_or_default()],
        )?;
        Ok(())
    }

    pub fn visit(&self, url: &str, title: &str) -> rusqlite::Result<i64> {
        // The host is parsed once on write so the inventory and a selective
        // clear can use an index instead of re-reading every URL.
        let host = crate::privacy::host_of(url).unwrap_or_default();
        self.0
            .prepare_cached("INSERT INTO visits(url, title, host) VALUES (?1, ?2, ?3)")?
            .execute(params![url, title, host])?;
        Ok(self.0.last_insert_rowid())
    }

    pub fn toggle(&mut self, url: &str, title: &str) -> rusqlite::Result<bool> {
        let tx = self
            .0
            .transaction_with_behavior(rusqlite::TransactionBehavior::Immediate)?;
        let removed = tx.execute("DELETE FROM bookmarks WHERE url = ?1", [url])? != 0;
        if !removed {
            tx.execute(
                "INSERT INTO bookmarks(url, title, host) VALUES (?1, ?2, ?3)",
                params![url, title, crate::privacy::host_of(url).unwrap_or_default()],
            )?;
        }
        tx.commit()?;
        Ok(!removed)
    }

    pub fn list(&self, history: bool, before: i64, query: &str) -> rusqlite::Result<Vec<Row>> {
        let sql = if history {
            "SELECT id,url,title,datetime(created_at,'unixepoch','localtime'),'[]'
             FROM visits WHERE id < ?1 AND (?3='' OR instr(lower(title),lower(?3))>0
                 OR instr(lower(url),lower(?3))>0) ORDER BY id DESC LIMIT ?2"
        } else {
            "SELECT id,url,title,datetime(created_at,'unixepoch','localtime'),folder
             FROM bookmarks WHERE id < ?1 AND (?3='' OR instr(lower(title),lower(?3))>0
                 OR instr(lower(url),lower(?3))>0) ORDER BY id DESC LIMIT ?2"
        };
        let mut stmt = self.0.prepare_cached(sql)?;
        let rows = stmt.query_map(params![before, PAGE_SIZE as i64 + 1, query], |row| {
            Ok(Row {
                id: row.get::<_, i64>(0)?.to_string(),
                url: row.get(1)?,
                title: row.get(2)?,
                date: row.get(3)?,
                folder: serde_json::from_str::<Vec<String>>(&row.get::<_, String>(4)?)
                    .unwrap_or_default()
                    .join(" / "),
            })
        })?;
        // LIMIT ?2 = PAGE_SIZE+1, so one reservation covers the whole page
        // instead of growing from zero across the keyset window.
        let mut output = Vec::with_capacity(PAGE_SIZE + 1);
        for row in rows {
            output.push(row?);
        }
        Ok(output)
    }

    /// Small offline suggestion window; never scan or return the whole history.
    pub fn suggest(&self, query: &str) -> rusqlite::Result<Vec<Row>> {
        if query.len() > 512 || query.chars().any(char::is_control) {
            return Err(rusqlite::Error::InvalidQuery);
        }
        let query = query.trim();
        if query.chars().count() < 2 {
            return Ok(Vec::new());
        }
        // Two bounded scans in result order instead of one UNION + sort: the
        // walk stops as soon as eight rows survive, so a common keystroke never
        // pays for sorting the whole candidate window. instr treats %, _ and
        // quotes literally; parameters never become SQL.
        const BOOKMARKS: &str = "SELECT id,url,title FROM
               (SELECT id,url,title FROM bookmarks ORDER BY id DESC LIMIT 256)
             WHERE instr(lower(url),lower(?1))>0 OR instr(lower(title),lower(?1))>0
             ORDER BY id DESC";
        const VISITS: &str = "SELECT id,url,title FROM
               (SELECT id,url,title FROM visits ORDER BY id DESC LIMIT 512)
             WHERE instr(lower(url),lower(?1))>0 OR instr(lower(title),lower(?1))>0
             ORDER BY id DESC";
        // Only the rows that survive keep an id string and a dedup key: the
        // candidate window is up to 768 rows, most of which are dropped here.
        let mut seen = std::collections::HashSet::with_capacity(8);
        let mut output = Vec::with_capacity(8);
        'sources: for sql in [BOOKMARKS, VISITS] {
            let mut stmt = self.0.prepare_cached(sql)?;
            let rows = stmt.query_map([query], |row| {
                Ok((
                    row.get::<_, i64>(0)?,
                    row.get::<_, String>(1)?,
                    row.get::<_, String>(2)?,
                ))
            })?;
            for row in rows {
                let (id, url, title) = row?;
                if !web_address(&url) || seen.contains(&url) {
                    continue;
                }
                seen.insert(url.clone());
                output.push(Row {
                    id: id.to_string(),
                    title: safe_title(&title),
                    url,
                    date: String::new(),
                    folder: String::new(),
                });
                if output.len() == 8 {
                    break 'sources;
                }
            }
        }
        Ok(output)
    }

    pub fn edit_bookmark(&self, id: i64, title: &str, folder: &str) -> rusqlite::Result<()> {
        let title = safe_title(title.trim());
        if title.is_empty() {
            return Err(rusqlite::Error::InvalidQuery);
        }
        // An empty parameter preserves imported folder components exactly.
        // A slash names the root when the user explicitly clears the folder.
        let path = if folder.is_empty() {
            None
        } else {
            let parts: Vec<&str> = folder
                .split('/')
                .map(str::trim)
                .filter(|s| !s.is_empty())
                .collect();
            if parts.len() > 8
                || parts
                    .iter()
                    .any(|s| s.chars().count() > 80 || safe_title(s) != *s)
            {
                return Err(rusqlite::Error::InvalidQuery);
            }
            Some(serde_json::to_string(&parts).map_err(|_| rusqlite::Error::InvalidQuery)?)
        };
        if self.0.execute(
            "UPDATE bookmarks SET title=?2,folder=coalesce(?3,folder) WHERE id=?1",
            params![id, title, path],
        )? != 1
        {
            return Err(rusqlite::Error::QueryReturnedNoRows);
        }
        Ok(())
    }

    pub fn remove(&self, history: bool, id: i64) -> rusqlite::Result<()> {
        let sql = if history {
            "DELETE FROM visits WHERE id = ?1"
        } else {
            "DELETE FROM bookmarks WHERE id = ?1"
        };
        self.0.prepare_cached(sql)?.execute([id])?;
        Ok(())
    }

    pub fn clear_history(&self) -> rusqlite::Result<()> {
        self.0.execute("DELETE FROM visits", [])?;
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::{
        path::PathBuf,
        sync::atomic::{AtomicU32, Ordering},
        time::{SystemTime, UNIX_EPOCH},
    };

    const EXAMPLE: &str = "https://example.com/";
    static NEXT: AtomicU32 = AtomicU32::new(0);

    /// The palette runs this on every debounced keystroke. The candidate
    /// window is bounded by SQL; what it costs per row is what this measures.
    #[test]
    fn suggestion_window_stays_bounded_and_allocation_light() {
        let fixture = Fixture::new();
        let store = Store::open(&fixture.0).unwrap();
        store
            .0
            .execute_batch(
                "WITH RECURSIVE n(i) AS (VALUES(1) UNION ALL SELECT i+1 FROM n WHERE i<512)
                 INSERT INTO visits(url,title) SELECT
                   'https://site'||i||'.example/some/fairly/long/path/segment/'||i,
                   'A reasonably long page title number '||i FROM n;
                 WITH RECURSIVE n(i) AS (VALUES(1) UNION ALL SELECT i+1 FROM n WHERE i<256)
                 INSERT INTO bookmarks(url,title) SELECT
                   'https://bookmark'||i||'.example/page/'||i,
                   'Bookmarked page with a long descriptive title '||i FROM n;",
            )
            .unwrap();
        let started = std::time::Instant::now();
        let mut rows = 0;
        for _ in 0..100 {
            rows += store.suggest("example").unwrap().len();
        }
        let elapsed = started.elapsed();
        println!(
            "suggest: 100 queries in {:?} ({:?} each, {} rows each)",
            elapsed,
            elapsed / 100,
            rows / 100
        );
        assert_eq!(rows / 100, 8);
        drop(store);
        let reopened = std::time::Instant::now();
        drop(Store::open(&fixture.0).unwrap());
        println!("reopen with 768 history rows: {:?}", reopened.elapsed());
    }

    /// The rewrite walks two bounded scans instead of one sorted UNION. This
    /// keeps the previous query as the reference and requires identical rows in
    /// identical order, including duplicates across bookmarks and visits and
    /// URLs that are not web addresses.
    #[test]
    fn suggestion_rewrite_matches_the_previous_query_exactly() {
        let fixture = Fixture::new();
        let store = Store::open(&fixture.0).unwrap();
        store
            .0
            .execute_batch(
                "WITH RECURSIVE n(i) AS (VALUES(1) UNION ALL SELECT i+1 FROM n WHERE i<300)
                 INSERT INTO bookmarks(url,title,host) SELECT
                   CASE WHEN i%11=0 THEN 'chrome://settings/page'||i
                        ELSE 'https://book'||i||'.example/a' END,
                   'Bookmark '||i, '' FROM n;
                 WITH RECURSIVE n(i) AS (VALUES(1) UNION ALL SELECT i+1 FROM n WHERE i<600)
                 INSERT INTO visits(url,title,host) SELECT
                   CASE WHEN i%5=0 THEN 'https://book'||((i%300)+1)||'.example/a'
                        ELSE 'https://visit'||i||'.example/b?q=example' END,
                   'Visit '||i, '' FROM n;",
            )
            .unwrap();
        const REFERENCE: &str = "WITH candidates AS (
               SELECT id,url,title,0 AS kind FROM
                 (SELECT id,url,title FROM bookmarks ORDER BY id DESC LIMIT 256)
               UNION ALL
               SELECT id,url,title,1 AS kind FROM
                 (SELECT id,url,title FROM visits ORDER BY id DESC LIMIT 512)
             ) SELECT id,url,title FROM candidates
               WHERE instr(lower(url),lower(?1))>0 OR instr(lower(title),lower(?1))>0
               ORDER BY kind,id DESC";
        for term in ["example", "book", "shared", "nothing-matches", "settings"] {
            let mut statement = store.0.prepare(REFERENCE).unwrap();
            let rows = statement
                .query_map([term], |row| {
                    Ok((
                        row.get::<_, i64>(0)?,
                        row.get::<_, String>(1)?,
                        row.get::<_, String>(2)?,
                    ))
                })
                .unwrap();
            let mut seen = std::collections::BTreeSet::new();
            let mut expected = Vec::new();
            for row in rows {
                let (id, url, title) = row.unwrap();
                if web_address(&url) && seen.insert(url.clone()) {
                    expected.push((id.to_string(), url, safe_title(&title)));
                    if expected.len() == 8 {
                        break;
                    }
                }
            }
            let actual: Vec<(String, String, String)> = store
                .suggest(term)
                .unwrap()
                .into_iter()
                .map(|row| (row.id, row.url, row.title))
                .collect();
            assert_eq!(actual, expected, "term {term:?}");
        }
    }

    /// `Store::open` runs `quick_check` on every launch; a dirty-close profile
    /// must not turn that gate into visible startup work.
    #[test]
    fn reopening_a_large_profile_measures_the_integrity_gate() {
        let fixture = Fixture::new();
        {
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
        }
        let started = std::time::Instant::now();
        let store = Store::open(&fixture.0).unwrap();
        println!("reopen with 100k visits: {:?}", started.elapsed());
        // A library search on a rare term has to walk the descending key range;
        // the page limit only bounds what is returned, not what is inspected.
        for term in ["Synthetic visit 99999", "visit", "zzz-not-here"] {
            let search = std::time::Instant::now();
            let page = store.list(true, i64::MAX, term).unwrap();
            println!(
                "history search {:?}: {} rows in {:?}",
                term,
                page.len(),
                search.elapsed()
            );
        }
        drop(store);
    }

    #[test]
    fn large_library_keeps_keyset_pages_bounded_and_profiles_separate() {
        let fixture = Fixture::new();
        let mut store = Store::open(&fixture.0).unwrap();
        {
            let tx = store.0.transaction().unwrap();
            tx.execute_batch("WITH RECURSIVE n(i) AS (VALUES(1) UNION ALL SELECT i+1 FROM n WHERE i<100000)
                INSERT INTO visits(url,title) SELECT 'https://example.com/visit/'||i,'Synthetic visit '||i FROM n;
                WITH RECURSIVE n(i) AS (VALUES(1) UNION ALL SELECT i+1 FROM n WHERE i<10000)
                INSERT INTO bookmarks(url,title) SELECT 'https://example.com/bookmark/'||i,'Synthetic bookmark '||i FROM n;").unwrap();
            tx.commit().unwrap();
        }
        let started = std::time::Instant::now();
        for history in [true, false] {
            let mut cursor = i64::MAX;
            for _ in 0..100 {
                let page = store.list(history, cursor, "").unwrap();
                assert_eq!(page.len(), PAGE_SIZE + 1);
                assert!(page
                    .windows(2)
                    .all(|pair| pair[0].id.parse::<i64>().unwrap()
                        > pair[1].id.parse::<i64>().unwrap()));
                cursor = page[PAGE_SIZE - 1].id.parse().unwrap();
            }
        }
        println!(
            "200 keyset pages over 100000 visits/10000 bookmarks: {:?}",
            started.elapsed()
        );
        assert_eq!(store.suggest("Synthetic").unwrap().len(), 8);
        let other = Store::open(&fixture.0.join("second-profile")).unwrap();
        assert!(other.list(true, i64::MAX, "").unwrap().is_empty());
        assert!(!other
            .bookmarked("https://example.com/bookmark/10000")
            .unwrap());
        drop(store);
        let reopened = Store::open(&fixture.0).unwrap();
        assert_eq!(reopened.list(true, i64::MAX, "").unwrap()[0].id, "100000");
    }

    /// Library search scans history backwards until it finds a page. With a term
    /// that does not occur, that is the whole table; this records the cost so a
    /// future index or a bounded window has a baseline.
    #[test]
    fn history_search_cost_when_the_term_is_absent() {
        let fixture = Fixture::new();
        let store = Store::open(&fixture.0).unwrap();
        store.0.execute_batch("BEGIN;").unwrap();
        let mut statement = store
            .0
            .prepare("INSERT INTO visits(url,title,host) VALUES(?1,?2,'')")
            .unwrap();
        for chunk in 0..200 {
            for index in 0..1000 {
                let i = chunk * 1000 + index;
                statement
                    .execute(params![
                        format!("https://site{i}.example/page{i}"),
                        format!("Title {i}")
                    ])
                    .unwrap();
            }
        }
        drop(statement);
        store.0.execute_batch("COMMIT;").unwrap();
        let hit = std::time::Instant::now();
        let found = store.list(true, i64::MAX, "site1999").unwrap();
        let hit_cost = hit.elapsed();
        let absent = std::time::Instant::now();
        let empty = store.list(true, i64::MAX, "zzz-not-here").unwrap();
        let absent_cost = absent.elapsed();
        assert_eq!(found.len(), PAGE_SIZE + 1);
        assert!(empty.is_empty());
        println!(
            "history search over 200,000 rows: frequent term {:?}, absent term {:?}",
            hit_cost, absent_cost
        );
    }

    /// `Store::open` runs a full `quick_check` before it hands out a handle, so
    /// startup cost grows with the profile. This records that cost next to the
    /// first history page on profiles of two sizes; it is measurement, not a
    /// policy change (an integrity gate is a safety feature).
    #[test]
    fn open_cost_with_a_large_profile() {
        for rows in [50_000usize, 200_000] {
            let fixture = Fixture::new();
            let store = Store::open(&fixture.0).unwrap();
            store.0.execute_batch("BEGIN;").unwrap();
            let mut statement = store
                .0
                .prepare("INSERT INTO visits(url,title,host) VALUES(?1,?2,'')")
                .unwrap();
            for chunk in 0..rows / 1000 {
                for index in 0..1000 {
                    let i = chunk * 1000 + index;
                    statement
                        .execute(params![
                            format!("https://site{i}.example/page{i}"),
                            format!("Title {i}")
                        ])
                        .unwrap();
                }
            }
            drop(statement);
            store.0.execute_batch("COMMIT;").unwrap();
            let bytes = fs::metadata(fixture.0.join("browser.sqlite3"))
                .map(|m| m.len())
                .unwrap_or(0);
            drop(store);
            let opened = std::time::Instant::now();
            let reopened = Store::open(&fixture.0).unwrap();
            let open_cost = opened.elapsed();
            let page = std::time::Instant::now();
            let listed = reopened.list(true, i64::MAX, "").unwrap();
            let page_cost = page.elapsed();
            assert_eq!(listed.len(), PAGE_SIZE + 1);
            println!(
                "open with {rows} visits ({bytes} bytes): {open_cost:?}; first page {page_cost:?}"
            );
            drop(reopened);
        }
    }

    struct Fixture(PathBuf);

    impl Fixture {
        fn new() -> Self {
            let stamp = SystemTime::now()
                .duration_since(UNIX_EPOCH)
                .unwrap()
                .as_nanos();
            let path = std::env::temp_dir().join(format!(
                "nort-storage-{}-{stamp}-{}",
                std::process::id(),
                NEXT.fetch_add(1, Ordering::Relaxed)
            ));
            fs::create_dir(&path).unwrap();
            Self(path)
        }
    }

    impl Drop for Fixture {
        fn drop(&mut self) {
            let _ = fs::remove_dir_all(&self.0);
        }
    }

    #[test]
    fn suggestions_are_local_bounded_unique_and_use_literal_queries() {
        let fixture = Fixture::new();
        let store = Store::open(&fixture.0).unwrap();
        for i in 0..12 {
            store
                .bookmark(&format!("https://example.com/{i}"), "Match title")
                .unwrap();
        }
        store
            .visit("https://example.com/11", "Match duplicate")
            .unwrap();
        let rows = store.suggest("MATCH").unwrap();
        assert_eq!(rows.len(), 8);
        assert_eq!(rows[0].url, "https://example.com/11");
        assert_eq!(
            rows.iter()
                .map(|r| &r.url)
                .collect::<std::collections::BTreeSet<_>>()
                .len(),
            8
        );
        store
            .bookmark("https://example.com/literal", "100%_ literal")
            .unwrap();
        assert_eq!(store.suggest("%_").unwrap().len(), 1);
        assert!(store.suggest("' OR 1=1 --").unwrap().is_empty());
        store.visit("javascript:bad", "bad unsafe address").unwrap();
        assert!(store.suggest("bad unsafe").unwrap().is_empty());
        assert!(store.suggest("m").unwrap().is_empty());
        assert!(store.suggest("bad\n").is_err());
        assert!(store.suggest(&"x".repeat(513)).is_err());
    }

    #[test]
    fn suggestions_search_only_the_bounded_recent_history_window() {
        let fixture = Fixture::new();
        let store = Store::open(&fixture.0).unwrap();
        store.0.execute_batch("BEGIN").unwrap();
        store
            .visit("https://example.com/old", "older unique needle")
            .unwrap();
        for i in 0..512 {
            store
                .visit(&format!("https://example.com/recent/{i}"), "Recent visit")
                .unwrap();
        }
        store.0.execute_batch("COMMIT").unwrap();
        assert!(store.suggest("older unique needle").unwrap().is_empty());
        assert_eq!(store.suggest("recent").unwrap().len(), 8);
        assert_eq!(
            store
                .0
                .query_row("SELECT count(*) FROM visits", [], |r| r.get::<_, i64>(0))
                .unwrap(),
            513
        );
    }

    #[test]
    fn bookmark_is_unique_and_survives_reopen() {
        let fixture = Fixture::new();
        {
            let store = Store::open(&fixture.0).unwrap();
            store.bookmark(EXAMPLE, "Example").unwrap();
            store.bookmark(EXAMPLE, "Other title").unwrap();
        }
        let mut store = Store::open(&fixture.0).unwrap();
        let rows = store.list(false, i64::MAX, "").unwrap();
        assert_eq!(rows.len(), 1);
        assert_eq!(rows[0].title, "Example");
        assert!(store.bookmarked(EXAMPLE).unwrap());
        assert!(!store.toggle(EXAMPLE, "Example").unwrap());
        assert!(store.list(false, i64::MAX, "").unwrap().is_empty());
    }

    #[test]
    fn library_search_and_edits_preserve_bookmark_identity() {
        let db = Store(Connection::open_in_memory().unwrap());
        db.0.execute_batch("CREATE TABLE bookmarks(id INTEGER PRIMARY KEY,url TEXT UNIQUE,title TEXT,created_at INTEGER,folder TEXT);").unwrap();
        db.0.execute(
            "INSERT INTO bookmarks VALUES(1,?1,'Before',0,'[\"Work\"]')",
            ["https://example.com/"],
        )
        .unwrap();
        assert_eq!(db.list(false, i64::MAX, "EXAMPLE").unwrap().len(), 1);
        assert!(db.list(false, i64::MAX, "%").unwrap().is_empty());
        db.edit_bookmark(1, "After", "").unwrap();
        let rows = db.list(false, i64::MAX, "After").unwrap();
        assert_eq!(rows.len(), 1);
        assert_eq!(rows[0].id, "1");
        assert_eq!(rows[0].folder, "Work");
        db.edit_bookmark(1, "After", "/").unwrap();
        assert!(db.list(false, i64::MAX, "").unwrap()[0].folder.is_empty());
        assert!(db.edit_bookmark(1, "", "").is_err());
    }

    #[test]
    fn history_pages_without_overlap_and_deletes_by_id() {
        let fixture = Fixture::new();
        let store = Store::open(&fixture.0).unwrap();
        let first = store.visit(EXAMPLE, "Example").unwrap();
        for _ in 0..PAGE_SIZE {
            store.visit(EXAMPLE, "Example").unwrap();
        }
        let newest = store.list(true, i64::MAX, "").unwrap();
        assert_eq!(newest.len(), PAGE_SIZE + 1);
        assert!(!newest[0].date.is_empty());
        let rest = store
            .list(true, newest[PAGE_SIZE - 1].id.parse().unwrap(), "")
            .unwrap();
        assert_eq!(rest.len(), 1);
        assert_eq!(rest[0].id, first.to_string());
        store.remove(true, first).unwrap();
        assert!(store.list(true, first + 1, "").unwrap().is_empty());
        assert_eq!(store.list(true, i64::MAX, "").unwrap().len(), PAGE_SIZE);
    }

    #[test]
    fn history_clear_is_explicit_and_leaves_bookmarks() {
        let fixture = Fixture::new();
        let mut store = Store::open(&fixture.0).unwrap();
        assert!(store.toggle(EXAMPLE, "Example").unwrap());
        store.visit(EXAMPLE, "Example").unwrap();
        drop(store);

        let store = Store::open(&fixture.0).unwrap();
        assert_eq!(store.list(true, i64::MAX, "").unwrap().len(), 1);
        store.clear_history().unwrap();
        assert!(store.list(true, i64::MAX, "").unwrap().is_empty());
        assert!(store.bookmarked(EXAMPLE).unwrap());
        let bookmark = &store.list(false, i64::MAX, "").unwrap()[0];
        store.remove(false, bookmark.id.parse().unwrap()).unwrap();
        assert!(!store.bookmarked(EXAMPLE).unwrap());
    }

    #[test]
    fn storage_failure_does_not_replace_existing_data() {
        let fixture = Fixture::new();
        let blocked = fixture.0.join("blocked");
        fs::write(&blocked, b"untouched").unwrap();
        assert!(Store::open(&blocked).is_err());
        assert_eq!(fs::read(blocked).unwrap(), b"untouched");

        let store = Store::open(&fixture.0).unwrap();
        store.bookmark(EXAMPLE, "Example").unwrap();
        store.0.pragma_update(None, "user_version", 999).unwrap();
        drop(store);
        assert!(Store::open(&fixture.0).is_err());
        let raw = Connection::open(fixture.0.join("browser.sqlite3")).unwrap();
        let count: i64 = raw
            .query_row("SELECT COUNT(*) FROM bookmarks", [], |row| row.get(0))
            .unwrap();
        assert_eq!(count, 1);
    }

    #[test]
    fn schema_two_upgrade_preserves_personal_and_separates_another_profile() {
        let fixture = Fixture::new();
        let old = Connection::open(fixture.0.join("browser.sqlite3")).unwrap();
        old.execute_batch("CREATE TABLE bookmarks(id INTEGER PRIMARY KEY,url TEXT UNIQUE,title TEXT,created_at INTEGER);
            INSERT INTO bookmarks VALUES(1,'https://example.com/','Before',0); PRAGMA user_version=2;").unwrap();
        drop(old);
        let personal = Store::open(&fixture.0).unwrap();
        assert!(personal.bookmarked(EXAMPLE).unwrap());
        assert!(personal.list(false, i64::MAX, "").unwrap()[0]
            .folder
            .is_empty());
        let second = Store::open(&fixture.0.join("Profiles").join("synthetic")).unwrap();
        assert!(!second.bookmarked(EXAMPLE).unwrap());
        second.bookmark("https://example.org/", "Second").unwrap();
        assert!(!personal.bookmarked("https://example.org/").unwrap());
    }
    #[test]
    fn open_enables_crash_safe_journaling_and_strict_integrity() {
        let fixture = Fixture::new();
        let store = Store::open(&fixture.0).unwrap();
        let mode: String = store
            .0
            .pragma_query_value(None, "journal_mode", |r| r.get(0))
            .unwrap();
        assert_eq!(mode.to_lowercase(), "wal");
        let synchronous: i64 = store
            .0
            .pragma_query_value(None, "synchronous", |r| r.get(0))
            .unwrap();
        assert_eq!(synchronous, 2);
        let foreign_keys: i64 = store
            .0
            .pragma_query_value(None, "foreign_keys", |r| r.get(0))
            .unwrap();
        assert_eq!(foreign_keys, 1);
    }

    #[test]
    fn committed_visits_survive_repeated_reopen_cycles() {
        let fixture = Fixture::new();
        for i in 0..50 {
            let store = Store::open(&fixture.0).unwrap();
            store
                .visit(&format!("https://example.com/cycle/{i}"), "cycle")
                .unwrap();
        }
        let reopened = Store::open(&fixture.0).unwrap();
        let total: i64 = reopened
            .0
            .query_row("SELECT count(*) FROM visits", [], |r| r.get(0))
            .unwrap();
        assert_eq!(total, 50);
        assert_eq!(
            reopened.list(true, i64::MAX, "").unwrap().len(),
            PAGE_SIZE + 1
        );
    }

    #[test]
    fn corrupt_profile_is_rejected_not_served() {
        let fixture = Fixture::new();
        fs::write(fixture.0.join("browser.sqlite3"), b"not a sqlite database").unwrap();
        assert!(Store::open(&fixture.0).is_err());
    }

    #[test]
    fn rejects_internal_and_credential_links_without_losing_routes() {
        assert!(web_address(EXAMPLE));
        assert!(web_address("https://example.com/?q=rust#local"));
        for url in [
            "https://nort.invalid/",
            "https://nort.invalid:443/",
            "https://user:pass@example.com/",
            "https://example.com/?access_token=secret",
            "https://example.com/#id_token=secret",
            "file:///private",
        ] {
            assert!(!web_address(url), "{url}");
        }
    }
}
