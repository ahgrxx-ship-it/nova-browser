//! M0027/FORTRESS Recovery Engine. Bounded local backups and corruption
//! recovery that never destroys the damaged profile: a failed database is moved
//! aside (`.corrupt`) and the newest good backup is restored in its place.
//! Synthetic profiles only.
use rusqlite::Connection;
use std::fs;
use std::path::{Path, PathBuf};
use std::time::{SystemTime, UNIX_EPOCH};

use crate::storage::Store;

const MAX_BACKUPS: usize = 5;
const DB_NAME: &str = "browser.sqlite3";
const BACKUP_DIR: &str = "backups";

fn stamp() -> u128 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .unwrap_or_default()
        .as_nanos()
}

fn backups_dir(directory: &Path) -> PathBuf {
    directory.join(BACKUP_DIR)
}

/// Write-ahead log must be folded into the main file before a byte copy, or the
/// backup would miss committed transactions still living in `-wal`.
fn checkpoint(db: &Connection) -> rusqlite::Result<()> {
    db.pragma_update(None, "wal_checkpoint", "TRUNCATE")?;
    Ok(())
}

/// Create a bounded local backup. Keeps the newest `MAX_BACKUPS`; older ones are
/// removed. Returns the backup path.
pub fn create(store: &Store, directory: &Path) -> rusqlite::Result<PathBuf> {
    if !directory.is_absolute() {
        return Err(rusqlite::Error::InvalidPath(directory.to_path_buf()));
    }
    checkpoint(&store.0)?;
    let dir = backups_dir(directory);
    fs::create_dir_all(&dir).map_err(|_| rusqlite::Error::InvalidPath(dir.clone()))?;
    let target = dir.join(format!("{}.sqlite3", stamp()));
    fs::copy(directory.join(DB_NAME), &target)
        .map_err(|_| rusqlite::Error::InvalidPath(target.clone()))?;
    prune(&dir)?;
    Ok(target)
}

fn prune(dir: &Path) -> rusqlite::Result<()> {
    let mut backups: Vec<PathBuf> = fs::read_dir(dir)
        .map_err(|_| rusqlite::Error::InvalidPath(dir.to_path_buf()))?
        .filter_map(Result::ok)
        .map(|entry| entry.path())
        .filter(|path| path.extension().is_some_and(|e| e == "sqlite3"))
        .collect();
    backups.sort();
    while backups.len() > MAX_BACKUPS {
        let oldest = backups.remove(0);
        let _ = fs::remove_file(oldest);
    }
    Ok(())
}

/// Newest good backup, or `None` when there is none.
pub fn latest(directory: &Path) -> Option<PathBuf> {
    let dir = backups_dir(directory);
    let mut backups: Vec<PathBuf> = fs::read_dir(dir)
        .ok()?
        .filter_map(Result::ok)
        .map(|entry| entry.path())
        .filter(|path| path.extension().is_some_and(|e| e == "sqlite3"))
        .collect();
    backups.sort();
    backups.pop()
}

/// Restore the newest backup without destroying the current file. A damaged or
/// unreadable database is renamed to `browser.sqlite3.corrupt` first.
pub fn restore(directory: &Path) -> rusqlite::Result<()> {
    let backup = latest(directory).ok_or(rusqlite::Error::InvalidQuery)?;
    let db = directory.join(DB_NAME);
    if db.exists() {
        let corrupt = directory.join(format!("{DB_NAME}.corrupt"));
        let _ = fs::remove_file(&corrupt);
        fs::rename(&db, &corrupt).map_err(|_| rusqlite::Error::InvalidPath(corrupt.clone()))?;
    }
    fs::copy(&backup, &db).map_err(|_| rusqlite::Error::InvalidPath(db.clone()))?;
    Ok(())
}

/// Open a store, recovering from the newest backup when the profile is damaged.
/// Never returns corrupt rows and never deletes the damaged file.
pub fn open_or_recover(directory: &Path) -> rusqlite::Result<Store> {
    match Store::open(directory) {
        Ok(store) => Ok(store),
        Err(first) => {
            restore(directory)?;
            Store::open(directory).map_err(|_| first)
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::sync::atomic::{AtomicU32, Ordering};

    static NEXT: AtomicU32 = AtomicU32::new(0);
    struct Fixture(PathBuf);
    impl Fixture {
        fn new() -> Self {
            let path = std::env::temp_dir().join(format!(
                "nort-recovery-{}-{}-{}",
                std::process::id(),
                stamp(),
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
    fn backup_is_bounded_and_restores_committed_data() {
        let fixture = Fixture::new();
        {
            let store = Store::open(&fixture.0).unwrap();
            store.visit("https://example.com/keep", "keep").unwrap();
            for i in 0..8 {
                create(&store, &fixture.0).unwrap();
                std::thread::sleep(std::time::Duration::from_millis(2));
                store
                    .visit(&format!("https://example.com/{i}"), "v")
                    .unwrap();
            }
        }
        let backups: Vec<_> = fs::read_dir(backups_dir(&fixture.0))
            .unwrap()
            .filter_map(Result::ok)
            .collect();
        assert_eq!(backups.len(), MAX_BACKUPS);
        // Damage the live database, then recover from the newest backup.
        fs::write(fixture.0.join(DB_NAME), b"corrupt").unwrap();
        let recovered = open_or_recover(&fixture.0).unwrap();
        assert!(!recovered.list(true, i64::MAX, "").unwrap().is_empty());
        assert!(fixture.0.join(format!("{DB_NAME}.corrupt")).exists());
    }

    #[test]
    fn recover_without_backup_returns_error_and_keeps_file() {
        let fixture = Fixture::new();
        fs::write(fixture.0.join(DB_NAME), b"corrupt").unwrap();
        assert!(open_or_recover(&fixture.0).is_err());
        assert_eq!(fs::read(fixture.0.join(DB_NAME)).unwrap(), b"corrupt");
    }
}
