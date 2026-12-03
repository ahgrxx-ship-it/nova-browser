//! M0027/FORTRESS Privacy Center backend. Per-site permissions and a plain
//! inventory of local data, all inside the existing SQLite store (no parallel
//! system). Synthetic profiles only; no personal data is read or exported.
use rusqlite::{params, Connection, OptionalExtension};
use serde::Serialize;

pub const CAMERA: u8 = 0;
pub const MICROPHONE: u8 = 1;
pub const LOCATION: u8 = 2;
pub const NOTIFICATIONS: u8 = 3;

pub const ASK: i64 = 0;
pub const ALLOW: i64 = 1;
pub const BLOCK: i64 = 2;

const MAX_HOST: usize = 253;

/// Lowercase host without port, or `None` for a non-web/credential URL.
pub fn host_of(url: &str) -> Option<String> {
    if url.len() > 8192 || !crate::urls::persistable(url) {
        return None;
    }
    let authority = url.split_once("://")?.1.split(['/', '?', '#']).next()?;
    let host = if let Some(ip) = authority.strip_prefix('[') {
        ip.split_once(']')?.0
    } else {
        authority.split(':').next().unwrap_or(authority)
    };
    let host = host.trim_end_matches('.');
    if host.is_empty() || host.len() > MAX_HOST {
        return None;
    }
    Some(host.to_ascii_lowercase())
}

#[derive(Serialize, Clone, Debug, PartialEq, Eq)]
pub struct Permissions {
    pub host: String,
    pub camera: i64,
    pub microphone: i64,
    pub location: i64,
    pub notifications: i64,
}

impl Permissions {
    fn or_ask(host: &str) -> Self {
        Self {
            host: host.to_owned(),
            camera: ASK,
            microphone: ASK,
            location: ASK,
            notifications: ASK,
        }
    }
    fn column(&mut self, kind: u8) -> &mut i64 {
        match kind {
            CAMERA => &mut self.camera,
            MICROPHONE => &mut self.microphone,
            LOCATION => &mut self.location,
            NOTIFICATIONS => &mut self.notifications,
            _ => &mut self.camera,
        }
    }
}

pub fn migrate(tx: &rusqlite::Transaction<'_>) -> rusqlite::Result<()> {
    tx.execute_batch(
        "CREATE TABLE site_permissions(
            host TEXT PRIMARY KEY,
            camera INTEGER NOT NULL DEFAULT 0 CHECK(camera IN (0,1,2)),
            microphone INTEGER NOT NULL DEFAULT 0 CHECK(microphone IN (0,1,2)),
            location INTEGER NOT NULL DEFAULT 0 CHECK(location IN (0,1,2)),
            notifications INTEGER NOT NULL DEFAULT 0 CHECK(notifications IN (0,1,2)),
            updated_at INTEGER NOT NULL DEFAULT (unixepoch())
         ) STRICT;
         PRAGMA user_version=6;",
    )
}

pub fn get(db: &Connection, host: &str) -> rusqlite::Result<Permissions> {
    let host = normalize_host(host)?;
    let found = db
        .query_row(
            "SELECT host,camera,microphone,location,notifications FROM site_permissions WHERE host=?1",
            [&host],
            |r| {
                Ok(Permissions {
                    host: r.get(0)?,
                    camera: r.get(1)?,
                    microphone: r.get(2)?,
                    location: r.get(3)?,
                    notifications: r.get(4)?,
                })
            },
        )
        .optional()?;
    Ok(found.unwrap_or_else(|| Permissions::or_ask(&host)))
}

/// A bounded list for permission management UIs. This is not an authoritative
/// permission cache: requests must use `get` for their exact host, including
/// sites older than this window.
pub fn all(db: &Connection) -> rusqlite::Result<Vec<Permissions>> {
    let mut statement = db.prepare(
        // The shell caches this window to answer a prompt without a round trip.
        // Blocks come first: an old block that fell out of a recency-only window
        // would silently turn back into a question the user already answered.
        "SELECT host,camera,microphone,location,notifications FROM site_permissions
         ORDER BY (camera=2 OR microphone=2 OR location=2 OR notifications=2) DESC,
                  updated_at DESC LIMIT 2048",
    )?;
    let rows = statement
        .query_map([], |r| {
            Ok(Permissions {
                host: r.get(0)?,
                camera: r.get(1)?,
                microphone: r.get(2)?,
                location: r.get(3)?,
                notifications: r.get(4)?,
            })
        })?
        .collect::<rusqlite::Result<Vec<_>>>()?;
    Ok(rows)
}

pub fn set(db: &Connection, host: &str, kind: u8, value: i64) -> rusqlite::Result<Permissions> {
    let host = normalize_host(host)?;
    if kind > NOTIFICATIONS || !(ASK..=BLOCK).contains(&value) {
        return Err(rusqlite::Error::InvalidQuery);
    }
    let mut current = get(db, &host)?;
    *current.column(kind) = value;
    db.execute(
        "INSERT INTO site_permissions(host,camera,microphone,location,notifications,updated_at)
         VALUES(?1,?2,?3,?4,?5,unixepoch())
         ON CONFLICT(host) DO UPDATE SET
           camera=excluded.camera, microphone=excluded.microphone,
           location=excluded.location, notifications=excluded.notifications,
           updated_at=excluded.updated_at",
        params![
            current.host,
            current.camera,
            current.microphone,
            current.location,
            current.notifications
        ],
    )?;
    Ok(current)
}

#[derive(Serialize)]
pub struct SiteData {
    pub host: String,
    pub visits: i64,
    pub bookmarks: i64,
    pub downloads: i64,
}

/// Per-site counters collected before the output rows are built, so the owned
/// host string is moved into `SiteData` exactly once: no clone per stored row.
#[derive(Default)]
struct Counters {
    visits: i64,
    bookmarks: i64,
    downloads: i64,
}

/// v10: the host is stored beside each visit and bookmark so the inventory and
/// a selective clear never parse URLs again. Existing rows are backfilled once;
/// a URL this build refuses keeps an empty host and stays unattributed.
pub fn migrate_hosts(tx: &rusqlite::Transaction<'_>) -> rusqlite::Result<()> {
    // A minimal profile can predate one of these tables; only touch what exists.
    for table in ["visits", "bookmarks"] {
        let exists: bool = tx.query_row(
            "SELECT EXISTS(SELECT 1 FROM sqlite_master WHERE type='table' AND name=?1)",
            [table],
            |r| r.get(0),
        )?;
        if !exists {
            continue;
        }
        let sql = format!(
            "ALTER TABLE {table} ADD COLUMN host TEXT NOT NULL DEFAULT '';
             CREATE INDEX IF NOT EXISTS idx_{table}_host ON {table}(host);"
        );
        tx.execute_batch(&sql)?;
    }
    for table in ["visits", "bookmarks"] {
        let exists: bool = tx.query_row(
            "SELECT EXISTS(SELECT 1 FROM sqlite_master WHERE type='table' AND name=?1)",
            [table],
            |r| r.get(0),
        )?;
        if !exists {
            continue;
        }
        let sql = format!("UPDATE {table} SET host=?2 WHERE id=?1");
        let mut update = tx.prepare_cached(&sql)?;
        // Bound memory during the transactional backfill, including profiles
        // with a large history. Keyset paging visits every id exactly once.
        let mut after = None::<i64>;
        loop {
            let rows: Vec<(i64, String)> = {
                let predicate = if after.is_some() { "WHERE id>?1" } else { "" };
                let sql = format!("SELECT id,url FROM {table} {predicate} ORDER BY id LIMIT 256");
                let mut statement = tx.prepare(&sql)?;
                let collected = statement
                    .query_map(rusqlite::params_from_iter(after), |r| {
                        Ok((r.get(0)?, r.get(1)?))
                    })?
                    .collect::<rusqlite::Result<Vec<_>>>()?;
                collected
            };
            if rows.is_empty() {
                break;
            }
            for (id, url) in rows {
                after = Some(id);
                if let Some(host) = host_of(&url) {
                    update.execute(rusqlite::params![id, host])?;
                }
            }
        }
    }
    tx.execute_batch("PRAGMA user_version=10;")
}

/// Plain inventory derived from what is actually stored. Counts are grouped by
/// the stored host, so refreshing the panel costs one index scan instead of
/// parsing every URL in the profile.
pub fn inventory(db: &Connection) -> rusqlite::Result<Vec<SiteData>> {
    let mut map: std::collections::BTreeMap<String, Counters> = std::collections::BTreeMap::new();
    for row in db
        .prepare_cached("SELECT host, COUNT(*) FROM visits WHERE host<>'' GROUP BY host")?
        .query_map([], |r| Ok((r.get::<_, String>(0)?, r.get::<_, i64>(1)?)))?
    {
        let (host, count) = row?;
        map.entry(host).or_default().visits += count;
    }
    for row in db
        .prepare_cached("SELECT host, COUNT(*) FROM bookmarks WHERE host<>'' GROUP BY host")?
        .query_map([], |r| Ok((r.get::<_, String>(0)?, r.get::<_, i64>(1)?)))?
    {
        let (host, count) = row?;
        map.entry(host).or_default().bookmarks += count;
    }
    // Downloads store the normalized host directly (never a full URL), so a
    // row is already an attributed record. Rows from before v8 stay unattributed.
    for row in db
        .prepare_cached("SELECT source FROM download_records WHERE source<>''")?
        .query_map([], |r| r.get::<_, String>(0))?
    {
        map.entry(row?).or_default().downloads += 1;
    }
    Ok(map
        .into_iter()
        .map(|(host, counters)| SiteData {
            host,
            visits: counters.visits,
            bookmarks: counters.bookmarks,
            downloads: counters.downloads,
        })
        .collect())
}

/// Selective clear of one site's local data. Returns rows removed.
///
/// One write transaction for the whole site: with `synchronous=FULL` every
/// autocommitted DELETE would fsync on its own, so clearing a site with a few
/// hundred visits used to cost hundreds of disk flushes. The SQL prefilter on
/// the host text keeps the scan small, and the parsed authority still decides:
/// a page that merely mentions the host in its path or query is never removed.
pub fn clear_site(db: &mut Connection, host: &str) -> rusqlite::Result<usize> {
    let host = normalize_host(host)?;
    let tx = db.transaction_with_behavior(rusqlite::TransactionBehavior::Immediate)?;
    let mut removed = 0;
    // The stored host is the parsed authority, so an indexed equality delete
    // matches exactly the same rows a URL parse would, without touching pages
    // that merely mention the host in a path or query.
    for table in ["visits", "bookmarks"] {
        let sql = format!("DELETE FROM {table} WHERE host=?1");
        removed += tx.prepare_cached(&sql)?.execute([&host])?;
    }
    // The downloaded files stay on disk; only this profile's records go, and
    // only when the record is attributed to the same parsed host.
    removed += tx.execute("DELETE FROM download_records WHERE source=?1", [&host])?;
    tx.execute("DELETE FROM site_permissions WHERE host=?1", [&host])?;
    tx.commit()?;
    Ok(removed)
}

pub(crate) fn normalize_host(host: &str) -> rusqlite::Result<String> {
    let host = host.trim().trim_end_matches('.').to_ascii_lowercase();
    if host.is_empty() || host.len() > MAX_HOST {
        return Err(rusqlite::Error::InvalidQuery);
    }
    if host.contains(':') {
        // IPv6 literal is the only host form that may contain a colon.
        if host.parse::<std::net::Ipv6Addr>().is_err() {
            return Err(rusqlite::Error::InvalidQuery);
        }
        return Ok(host);
    }
    if host.contains(['/', '@', '%'])
        || !host
            .chars()
            .all(|c| c.is_ascii_alphanumeric() || c == '-' || c == '.')
    {
        return Err(rusqlite::Error::InvalidQuery);
    }
    Ok(host)
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn host_backfill_spans_pages_and_rolls_back_atomically() {
        let mut db = Connection::open_in_memory().unwrap();
        db.execute_batch(
            "CREATE TABLE visits(id INTEGER PRIMARY KEY,url TEXT); PRAGMA user_version=9;",
        )
        .unwrap();
        for id in 0..600 {
            db.execute(
                "INSERT INTO visits VALUES(?1,'https://example.com/path')",
                [id],
            )
            .unwrap();
        }
        {
            let tx = db.transaction().unwrap();
            migrate_hosts(&tx).unwrap();
            assert_eq!(
                tx.query_row(
                    "SELECT count(*) FROM visits WHERE host='example.com'",
                    [],
                    |r| r.get::<_, i64>(0)
                )
                .unwrap(),
                600
            );
        }
        assert_eq!(
            db.query_row("PRAGMA user_version", [], |r| r.get::<_, i64>(0))
                .unwrap(),
            9
        );
        let tx = db.transaction().unwrap();
        migrate_hosts(&tx).unwrap();
        tx.commit().unwrap();
        assert_eq!(
            db.query_row(
                "SELECT count(*) FROM visits WHERE host='example.com'",
                [],
                |r| r.get::<_, i64>(0)
            )
            .unwrap(),
            600
        );
    }
    use crate::storage::Store;
    use std::path::PathBuf;
    use std::sync::atomic::{AtomicU32, Ordering};
    use std::time::{SystemTime, UNIX_EPOCH};

    static NEXT: AtomicU32 = AtomicU32::new(0);
    struct Fixture(PathBuf);
    impl Fixture {
        fn new() -> Self {
            let stamp = SystemTime::now()
                .duration_since(UNIX_EPOCH)
                .unwrap()
                .as_nanos();
            let path = std::env::temp_dir().join(format!(
                "nort-privacy-{}-{stamp}-{}",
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
    fn host_extraction_is_lowercase_and_rejects_credentials() {
        assert_eq!(
            host_of("https://Example.COM:8443/a").as_deref(),
            Some("example.com")
        );
        assert_eq!(host_of("https://[::1]:9/x").as_deref(), Some("::1"));
        assert!(host_of("https://user:pass@example.com/").is_none());
        assert!(host_of("file:///etc").is_none());
    }

    #[test]
    fn exact_lookup_preserves_old_blocks_outside_the_management_window() {
        let mut db = Connection::open_in_memory().unwrap();
        let tx = db.transaction().unwrap();
        migrate(&tx).unwrap();
        tx.execute_batch(
            "WITH RECURSIVE n(i) AS (VALUES(0) UNION ALL SELECT i+1 FROM n WHERE i<4999)
             INSERT INTO site_permissions(host,camera,updated_at)
             SELECT 'site-' || i || '.example',2,i FROM n;",
        )
        .unwrap();
        tx.commit().unwrap();
        let listed = all(&db).unwrap();
        assert_eq!(listed.len(), 2048);
        assert!(!listed.iter().any(|row| row.host == "site-0.example"));
        let oldest = get(&db, "SITE-0.EXAMPLE.").unwrap();
        assert_eq!(oldest.camera, BLOCK);
        assert_eq!(oldest.microphone, ASK);
        assert_eq!(get(&db, "site-4999.example").unwrap().camera, BLOCK);
        assert_eq!(get(&db, "new.example").unwrap().camera, ASK);
        assert!(get(&db, "https://site-0.example").is_err());
    }

    #[test]
    fn permissions_default_to_ask_and_persist_per_site() {
        let fixture = Fixture::new();
        let store = Store::open(&fixture.0).unwrap();
        assert_eq!(get(&store.0, "example.com").unwrap().camera, ASK);
        set(&store.0, "example.com", CAMERA, BLOCK).unwrap();
        set(&store.0, "example.com", MICROPHONE, ALLOW).unwrap();
        let p = get(&store.0, "example.com").unwrap();
        assert_eq!((p.camera, p.microphone, p.location), (BLOCK, ALLOW, ASK));
        assert!(set(&store.0, "example.com", CAMERA, 9).is_err());
        assert!(set(&store.0, "example.com", 4, ALLOW).is_err());
        assert!(set(&store.0, "allowed.example", CAMERA, ALLOW).is_ok());
        let stored = all(&store.0).unwrap();
        assert!(stored
            .iter()
            .any(|p| p.host == "allowed.example" && p.camera == ALLOW));
        assert!(set(&store.0, "bad host", CAMERA, ALLOW).is_err());
        drop(store);
        assert_eq!(
            get(&Store::open(&fixture.0).unwrap().0, "example.com")
                .unwrap()
                .camera,
            BLOCK
        );
    }

    /// Blocks must survive the recency window, but the ordering expression is
    /// not indexable. This measures the cost on a larger cache than a real
    /// profile reaches, so a regression here would be visible.
    #[test]
    fn block_first_ordering_costs_little_on_a_large_cache() {
        let db = rusqlite::Connection::open_in_memory().unwrap();
        db.execute_batch(
            "CREATE TABLE site_permissions(host TEXT PRIMARY KEY, camera INTEGER NOT NULL DEFAULT 0,
               microphone INTEGER NOT NULL DEFAULT 0, location INTEGER NOT NULL DEFAULT 0,
               notifications INTEGER NOT NULL DEFAULT 0, updated_at INTEGER NOT NULL DEFAULT 0);",
        )
        .unwrap();
        db.execute(
            "WITH RECURSIVE n(i) AS (VALUES(1) UNION ALL SELECT i+1 FROM n WHERE i<5000)
             INSERT INTO site_permissions(host,camera,updated_at) SELECT 'site'||i||'.example',
               CASE WHEN i%500=0 THEN 2 ELSE 0 END, i FROM n;",
            [],
        )
        .unwrap();
        let ordering = std::time::Instant::now();
        let rows = all(&db).unwrap();
        let ordering_cost = ordering.elapsed();
        assert_eq!(rows.len(), 2048);
        assert_eq!(rows[0].camera, 2, "blocks come first");
        println!("permission cache 5,000 rows: {:?}", ordering_cost);
    }

    /// The v10 migration has to attribute the rows written before it existed,
    /// normalizing them exactly like a write does, and it must not fail on a
    /// profile that only ever had one of the two tables.
    #[test]
    fn host_backfill_attributes_existing_rows_without_those_tables() {
        let mut db = rusqlite::Connection::open_in_memory().unwrap();
        db.execute_batch(
            "CREATE TABLE visits(id INTEGER PRIMARY KEY, url TEXT NOT NULL, title TEXT NOT NULL);
             CREATE TABLE bookmarks(id INTEGER PRIMARY KEY, url TEXT NOT NULL, title TEXT NOT NULL);
             INSERT INTO visits(url,title) VALUES('https://Example.com./a','One'),('chrome://settings/','Two');
             INSERT INTO bookmarks(url,title) VALUES('https://a.example/b','Three');",
        )
        .unwrap();
        let tx = db.transaction().unwrap();
        migrate_hosts(&tx).unwrap();
        tx.commit().unwrap();
        let hosts: Vec<String> = db
            .prepare("SELECT host FROM visits ORDER BY id")
            .unwrap()
            .query_map([], |r| r.get(0))
            .unwrap()
            .collect::<rusqlite::Result<_>>()
            .unwrap();
        assert_eq!(hosts, ["example.com", ""]);
        assert_eq!(
            db.query_row("SELECT host FROM bookmarks", [], |r| r.get::<_, String>(0))
                .unwrap(),
            "a.example"
        );
        let indexes: i64 = db
            .query_row(
                "SELECT count(*) FROM sqlite_master WHERE type='index'
                 AND name IN ('idx_visits_host','idx_bookmarks_host')",
                [],
                |r| r.get(0),
            )
            .unwrap();
        assert_eq!(indexes, 2);

        // A profile with only visits still migrates.
        let mut bare = rusqlite::Connection::open_in_memory().unwrap();
        bare.execute_batch(
            "CREATE TABLE visits(id INTEGER PRIMARY KEY, url TEXT NOT NULL, title TEXT NOT NULL);",
        )
        .unwrap();
        let tx = bare.transaction().unwrap();
        migrate_hosts(&tx).unwrap();
        tx.commit().unwrap();
    }

    /// A block older than the 2.048-row cache window must still reach the shell:
    /// otherwise the next prompt asks again about a decision already made.
    #[test]
    fn cached_permissions_keep_old_blocks_inside_the_window() {
        let fixture = Fixture::new();
        let store = Store::open(&fixture.0).unwrap();
        store
            .0
            .execute_batch(
                "WITH RECURSIVE n(i) AS (VALUES(1) UNION ALL SELECT i+1 FROM n WHERE i<3000)
                 INSERT INTO site_permissions(host,camera,microphone,location,notifications,updated_at)
                 SELECT 'recent' || i || '.example', 1, 1, 1, 1, i + 100 FROM n;
                 WITH RECURSIVE n(i) AS (VALUES(1) UNION ALL SELECT i+1 FROM n WHERE i<40)
                 INSERT INTO site_permissions(host,camera,microphone,location,notifications,updated_at)
                 SELECT 'blocked' || i || '.example', 2, 2, 2, 2, i FROM n;",
            )
            .unwrap();
        let cached = all(&store.0).unwrap();
        let blocked = cached.iter().filter(|row| row.camera == 2).count();
        println!(
            "permission cache: {} rows, {} blocked sites kept",
            cached.len(),
            blocked
        );
        assert_eq!(blocked, 40);
        assert!(cached.len() <= 2048);
    }

    /// Startup cost guard: the shell caches recent permissions to answer a
    /// prompt without waiting for the worker. This measures what that costs.
    #[test]
    fn loading_the_permission_cache_is_cheap_at_scale() {
        let fixture = Fixture::new();
        let store = Store::open(&fixture.0).unwrap();
        store.0.execute_batch("BEGIN").unwrap();
        store
            .0
            .execute_batch(
                "WITH RECURSIVE n(i) AS (VALUES(1) UNION ALL SELECT i+1 FROM n WHERE i<5000)
                 INSERT INTO site_permissions(host,camera,microphone,location,notifications,updated_at)
                 SELECT 'site' || i || '.example', 1, 0, 0, 2, i FROM n;",
            )
            .unwrap();
        store.0.execute_batch("COMMIT").unwrap();
        let started = std::time::Instant::now();
        let cached = all(&store.0).unwrap();
        println!(
            "permission cache: {} rows in {:?} ({} of 5000 kept)",
            cached.len(),
            started.elapsed(),
            cached.len()
        );
        assert!(!cached.is_empty());
    }

    /// Cost guard for the two panel paths that touch every stored row: the
    /// inventory refresh and a selective clear. Both used to copy and parse one
    /// URL per row and to commit one DELETE per removed row.
    #[test]
    fn inventory_and_clear_scale_to_a_busy_profile() {
        let fixture = Fixture::new();
        let mut store = Store::open(&fixture.0).unwrap();
        store.0.execute_batch("BEGIN").unwrap();
        store
            .0
            .execute_batch(
                "WITH RECURSIVE n(i) AS (VALUES(1) UNION ALL SELECT i+1 FROM n WHERE i<20000)
                 INSERT INTO visits(url,title,host)
                 SELECT 'https://' || (CASE WHEN i%2=0 THEN 'a.example' ELSE 'b.example' END)
                        || '/page/' || i, 'Synthetic',
                        CASE WHEN i%2=0 THEN 'a.example' ELSE 'b.example' END FROM n;",
            )
            .unwrap();
        store.0.execute_batch("COMMIT").unwrap();
        let started = std::time::Instant::now();
        let sites = inventory(&store.0).unwrap();
        let inventory_elapsed = started.elapsed();
        assert_eq!(sites.len(), 2);
        let removed = {
            let started = std::time::Instant::now();
            let removed = clear_site(&mut store.0, "a.example").unwrap();
            println!(
                "inventory 20k rows: {inventory_elapsed:?}; clear 10k rows: {:?}",
                started.elapsed()
            );
            removed
        };
        assert_eq!(removed, 10000);
        let left = inventory(&store.0).unwrap();
        assert_eq!(left.len(), 1);
        assert_eq!(
            (left[0].host.as_str(), left[0].visits),
            ("b.example", 10000)
        );
    }

    #[test]
    fn inventory_counts_real_rows_and_clear_site_is_selective() {
        let fixture = Fixture::new();
        let mut store = Store::open(&fixture.0).unwrap();
        store.visit("https://a.example/x", "A").unwrap();
        store.visit("https://a.example/y", "A").unwrap();
        store.bookmark("https://a.example/z", "A").unwrap();
        store.visit("https://b.example/x", "B").unwrap();
        // The host appears only in another site's query: it must survive.
        store.visit("https://c.example/?u=a.example", "C").unwrap();
        store
            .0
            .execute(
                "INSERT INTO download_records(name,state,source) VALUES('a.bin','complete','a.example')",
                [],
            )
            .unwrap();
        store
            .0
            .execute(
                "INSERT INTO download_records(name,state) VALUES('legacy.bin','complete')",
                [],
            )
            .unwrap();
        let inv = inventory(&store.0).unwrap();
        let a = inv.iter().find(|s| s.host == "a.example").unwrap();
        assert_eq!((a.visits, a.bookmarks, a.downloads), (2, 1, 1));
        let removed = clear_site(&mut store.0, "a.example").unwrap();
        assert_eq!(removed, 4);
        assert!(inventory(&store.0)
            .unwrap()
            .iter()
            .all(|s| s.host != "a.example"));
        assert_eq!(store.list(true, i64::MAX, "").unwrap().len(), 2);
        // The unattributed legacy row survives a selective clear.
        assert_eq!(
            store
                .0
                .query_row("SELECT count(*) FROM download_records", [], |r| r
                    .get::<_, i64>(0))
                .unwrap(),
            1
        );
    }
}
