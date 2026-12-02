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

/// Every stored row, newest first, for the browser's in-memory permission
/// cache. Bounded so a huge profile cannot stall startup.
pub fn all(db: &Connection) -> rusqlite::Result<Vec<Permissions>> {
    let mut statement = db.prepare(
        "SELECT host,camera,microphone,location,notifications FROM site_permissions
         ORDER BY updated_at DESC LIMIT 2048",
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

/// Plain inventory derived from what is actually stored. `LIKE` is escaped so a
/// host cannot widen the match; the trailing dot is the label boundary.
pub fn inventory(db: &Connection) -> rusqlite::Result<Vec<SiteData>> {
    let mut map: std::collections::BTreeMap<String, SiteData> = std::collections::BTreeMap::new();
    let empty = |host: String| SiteData {
        host,
        visits: 0,
        bookmarks: 0,
        downloads: 0,
    };
    let add = |map: &mut std::collections::BTreeMap<String, SiteData>, url: &str, field: u8| {
        if let Some(host) = host_of(url) {
            let entry = map.entry(host.clone()).or_insert_with(|| empty(host));
            match field {
                0 => entry.visits += 1,
                _ => entry.bookmarks += 1,
            }
        }
    };
    for row in db
        .prepare("SELECT url FROM visits")?
        .query_map([], |r| r.get::<_, String>(0))?
    {
        add(&mut map, &row?, 0);
    }
    for row in db
        .prepare("SELECT url FROM bookmarks")?
        .query_map([], |r| r.get::<_, String>(0))?
    {
        add(&mut map, &row?, 1);
    }
    // Downloads store the normalized host directly (never a full URL), so a
    // row is already an attributed record. Rows from before v8 stay unattributed.
    for row in db
        .prepare("SELECT source FROM download_records WHERE source<>''")?
        .query_map([], |r| r.get::<_, String>(0))?
    {
        let host = row?;
        map.entry(host.clone())
            .or_insert_with(|| empty(host))
            .downloads += 1;
    }
    Ok(map.into_values().collect())
}

/// Selective clear of one site's local data. Returns rows removed.
pub fn clear_site(db: &Connection, host: &str) -> rusqlite::Result<usize> {
    let host = normalize_host(host)?;
    // Match the parsed authority, never a substring: a page that merely
    // mentions the host in its path or query must not lose its data.
    let mut removed = 0;
    for table in ["visits", "bookmarks"] {
        let rows = {
            let sql = format!("SELECT id,url FROM {table}");
            let mut statement = db.prepare(&sql)?;
            let rows = statement
                .query_map([], |r| Ok((r.get::<_, i64>(0)?, r.get::<_, String>(1)?)))?
                .collect::<rusqlite::Result<Vec<_>>>()?;
            rows
        };
        let delete = format!("DELETE FROM {table} WHERE id=?1");
        for (id, url) in rows {
            if host_of(&url).as_deref() == Some(host.as_str()) {
                removed += db.execute(&delete, [id])?;
            }
        }
    }
    // The downloaded files stay on disk; only this profile's records go, and
    // only when the record is attributed to the same parsed host.
    removed += db.execute("DELETE FROM download_records WHERE source=?1", [&host])?;
    db.execute("DELETE FROM site_permissions WHERE host=?1", [&host])?;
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

    #[test]
    fn inventory_counts_real_rows_and_clear_site_is_selective() {
        let fixture = Fixture::new();
        let store = Store::open(&fixture.0).unwrap();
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
        let removed = clear_site(&store.0, "a.example").unwrap();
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
