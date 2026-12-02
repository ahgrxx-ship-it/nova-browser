//! Local, profile-scoped downloads. CEF writes only to a new staging directory.
//! Completed files receive an Internet zone before an atomic no-replace publish.
use rusqlite::{params, Connection, OptionalExtension, Transaction};
use serde::Deserialize;
use serde_json::{json, Value};
use std::{
    collections::HashMap,
    fs, io,
    path::{Component, Path, PathBuf},
    sync::atomic::{AtomicU64, Ordering},
};

pub fn migrate(tx: &Transaction<'_>) -> rusqlite::Result<()> {
    tx.execute_batch("CREATE TABLE download_records(
        id INTEGER PRIMARY KEY, name TEXT NOT NULL, state TEXT NOT NULL,
        path TEXT, size INTEGER NOT NULL DEFAULT 0,
        created INTEGER NOT NULL DEFAULT (unixepoch())) STRICT;
        CREATE TABLE download_options(id INTEGER PRIMARY KEY CHECK(id=1),folder TEXT NOT NULL) STRICT;
        PRAGMA user_version=4;")
}

/// v8: attribute a download to the site that started it, so the privacy
/// inventory can report it and a selective clear can drop only its records.
/// Only the lowercase host is stored; paths and query strings may carry
/// tokens and are never persisted. Existing rows keep an empty source.
pub fn migrate_origin(tx: &Transaction<'_>) -> rusqlite::Result<()> {
    tx.execute_batch(
        "ALTER TABLE download_records ADD COLUMN source TEXT NOT NULL DEFAULT '';
         PRAGMA user_version=8;",
    )
}

/// Normalizes the origin reported with a download into a stored host. An absent
/// origin stays empty; an unparsable one is rejected instead of guessed.
fn source_host(origin: &str) -> rusqlite::Result<String> {
    if origin.is_empty() {
        return Ok(String::new());
    }
    crate::privacy::host_of(origin).ok_or_else(io_error)
}

pub(crate) fn unsafe_name(name: &str) -> bool {
    let stem = name
        .split('.')
        .next()
        .unwrap_or("")
        .trim_end()
        .to_ascii_uppercase();
    name.is_empty()
        || name == "."
        || name == ".."
        || name.ends_with(['.', ' '])
        || name.encode_utf16().count() > 160
        || name.chars().any(|c| {
            c.is_control()
                || "<>:\"/\\|?*".contains(c)
                || matches!(c, '\u{202a}'..='\u{202e}' | '\u{2066}'..='\u{2069}')
        })
        || matches!(
            stem.as_str(),
            "CON" | "CONIN$" | "CONOUT$" | "PRN" | "AUX" | "NUL" | "CLOCK$"
        )
        || ["COM", "LPT"].iter().any(|prefix| {
            stem.strip_prefix(prefix)
                .is_some_and(|n| n.chars().count() == 1 && "0123456789¹²³".contains(n))
        })
        || [
            ".lnk",
            ".url",
            ".scf",
            ".library-ms",
            ".search-ms",
            ".website",
        ]
        .iter()
        .any(|ext| name.to_ascii_lowercase().ends_with(ext))
}

fn io_error() -> rusqlite::Error {
    rusqlite::Error::InvalidQuery
}
pub(crate) fn safe_dir(path: &Path, profile: &Path) -> bool {
    if !path.is_absolute()
        || path.parent().is_none()
        || path
            .components()
            .any(|p| matches!(p, Component::ParentDir | Component::CurDir))
    {
        return false;
    }
    #[cfg(windows)]
    {
        use std::path::Prefix;
        if !matches!(path.components().next(), Some(Component::Prefix(p)) if matches!(p.kind(),Prefix::Disk(_)))
        {
            return false;
        }
        let text = path.to_string_lossy();
        if text.get(2..).is_none_or(|rest| {
            rest.contains(':') || rest.split(['\\', '/']).any(|s| s.ends_with([' ', '.']))
        }) {
            return false;
        }
        let mut root: Vec<u16> = text[..2].encode_utf16().collect();
        root.extend([b'\\' as u16, 0]);
        #[link(name = "kernel32")]
        extern "system" {
            fn GetDriveTypeW(path: *const u16) -> u32;
        }
        if !matches!(unsafe { GetDriveTypeW(root.as_ptr()) }, 2 | 3) {
            return false;
        }
    }
    // Resolve aliases such as DOS short names before comparing protected paths.
    let Ok(actual) = fs::canonicalize(path) else {
        return false;
    };
    let protected = std::iter::once(profile.to_path_buf())
        .chain(
            std::env::current_exe()
                .ok()
                .and_then(|p| p.parent().map(Path::to_owned)),
        )
        .chain(
            [
                "WINDIR",
                "APPDATA",
                "LOCALAPPDATA",
                "ProgramData",
                "ProgramFiles",
                "ProgramFiles(x86)",
            ]
            .into_iter()
            .filter_map(std::env::var_os)
            .map(PathBuf::from),
        );
    !protected.filter_map(|p| fs::canonicalize(p).ok()).any(|p| {
        #[cfg(windows)]
        {
            Path::new(&actual.to_string_lossy().to_lowercase())
                .starts_with(p.to_string_lossy().to_lowercase())
        }
        #[cfg(not(windows))]
        {
            actual.starts_with(p)
        }
    })
}

#[cfg(windows)]
fn hold_directory(dir: &Path) -> io::Result<fs::File> {
    use std::os::windows::fs::{MetadataExt, OpenOptionsExt};
    const BACKUP_SEMANTICS: u32 = 0x02000000;
    const OPEN_REPARSE_POINT: u32 = 0x00200000;
    let f = fs::OpenOptions::new()
        .access_mode(0x80)
        .share_mode(3)
        .custom_flags(BACKUP_SEMANTICS | OPEN_REPARSE_POINT)
        .open(dir)?;
    let m = f.metadata()?;
    if !m.is_dir() || m.file_attributes() & 0x400 != 0 {
        return Err(io::ErrorKind::InvalidInput.into());
    }
    Ok(f)
}
#[cfg(not(windows))]
fn hold_directory(dir: &Path) -> io::Result<fs::File> {
    if !fs::symlink_metadata(dir)?.is_dir() {
        return Err(io::ErrorKind::InvalidInput.into());
    }
    fs::File::open(dir)
}

pub(crate) fn pin_chain(dir: &Path) -> io::Result<Vec<fs::File>> {
    let mut parents: Vec<_> = dir.ancestors().collect();
    parents.reverse();
    parents.into_iter().map(hold_directory).collect()
}

struct Stage {
    row: i64,
    name: String,
    folder: PathBuf,
    directory: PathBuf,
    guards: Vec<fs::File>,
}
impl Stage {
    fn new(folder: &Path, name: &str, profile: &Path) -> io::Result<Self> {
        if unsafe_name(name) || !safe_dir(folder, profile) {
            return Err(io::ErrorKind::InvalidInput.into());
        }
        let mut guards = pin_chain(folder)?;
        static NEXT: AtomicU64 = AtomicU64::new(0);
        for _ in 0..32 {
            let nonce = NEXT.fetch_add(1, Ordering::Relaxed);
            let stamp = std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap_or_default()
                .as_nanos();
            let dir = folder.join(format!(
                ".nort-transfer-{:x}-{stamp:x}-{nonce:x}",
                std::process::id()
            ));
            match fs::create_dir(&dir) {
                Ok(()) => {
                    guards.push(hold_directory(&dir)?);
                    return Ok(Self {
                        row: 0,
                        name: name.into(),
                        folder: folder.into(),
                        directory: dir,
                        guards,
                    });
                }
                Err(e) if e.kind() == io::ErrorKind::AlreadyExists => continue,
                Err(e) => return Err(e),
            }
        }
        Err(io::ErrorKind::AlreadyExists.into())
    }
    fn payload(&self) -> PathBuf {
        self.directory.join("payload.download")
    }
    fn retained_payload(&self) -> Option<(PathBuf, u64)> {
        let payload = self.payload();
        let metadata = fs::symlink_metadata(&payload).ok()?;
        if !metadata.is_file() {
            return None;
        }
        #[cfg(windows)]
        {
            use std::os::windows::fs::MetadataExt;
            if metadata.file_attributes() & 0x400 != 0 {
                return None;
            }
        }
        Some((payload, metadata.len()))
    }

    fn publish(&self) -> io::Result<(PathBuf, u64)> {
        let stage = self.payload();
        let m = fs::symlink_metadata(&stage)?;
        if !m.is_file() {
            return Err(io::ErrorKind::InvalidData.into());
        }
        #[cfg(windows)]
        let locked = mark_for_windows(&stage)?;
        let orig = Path::new(&self.name);
        let stem = orig.file_stem().unwrap_or_default().to_string_lossy();
        let ext = orig
            .extension()
            .map(|x| format!(".{}", x.to_string_lossy()))
            .unwrap_or_default();
        for i in 0..1000 {
            let name = if i == 0 {
                self.name.clone()
            } else {
                format!("{stem} ({i}){ext}")
            };
            let target = self.folder.join(name);
            #[cfg(windows)]
            let publication = publish_new(&locked, &target);
            #[cfg(not(windows))]
            let publication = publish_new(&stage, &target);
            match publication {
                Ok(()) => return Ok((target, m.len())),
                Err(e) if e.kind() == io::ErrorKind::AlreadyExists => continue,
                Err(e) => return Err(e),
            }
        }
        Err(io::ErrorKind::AlreadyExists.into())
    }
}
impl Drop for Stage {
    fn drop(&mut self) {
        // CEF owns partial-file cleanup; never recursively remove a directory.
        self.guards.pop();
        let _ = fs::remove_dir(&self.directory);
    }
}
#[cfg(windows)]
fn mark_for_windows(path: &Path) -> io::Result<fs::File> {
    use std::io::Write;
    use std::os::windows::fs::{MetadataExt, OpenOptionsExt};
    let f = fs::OpenOptions::new()
        .access_mode(0x00010000 | 0x80) // DELETE and FILE_READ_ATTRIBUTES for a handle-based rename.
        .share_mode(1 | 2) // no rename/unlink while the ADS is being marked
        .custom_flags(0x00200000)
        .open(path)?;
    use std::os::windows::io::AsRawHandle;
    #[repr(C)]
    #[derive(Default)]
    struct StandardInfo {
        allocation: i64,
        size: i64,
        links: u32,
        deleting: u8,
        directory: u8,
    }
    #[link(name = "kernel32")]
    extern "system" {
        fn GetFileInformationByHandleEx(
            file: *mut std::ffi::c_void,
            kind: i32,
            data: *mut std::ffi::c_void,
            size: u32,
        ) -> i32;
    }
    let mut info = StandardInfo::default();
    if unsafe {
        GetFileInformationByHandleEx(
            f.as_raw_handle(),
            1,
            (&mut info as *mut StandardInfo).cast(),
            std::mem::size_of::<StandardInfo>() as u32,
        )
    } == 0
    {
        return Err(io::Error::last_os_error());
    }
    if info.links != 1
        || info.deleting != 0
        || info.directory != 0
        || f.metadata()?.file_attributes() & 0x400 != 0
    {
        return Err(io::ErrorKind::InvalidData.into());
    }
    // Chromium may already have attached source metadata. Leave a valid Internet
    // or Restricted zone intact. Otherwise write the Internet zone.
    let mut tag = path.as_os_str().to_owned();
    tag.push(":Zone.Identifier");
    let marked = fs::read_to_string(&tag).is_ok_and(|t| {
        t.lines()
            .any(|l| matches!(l.trim(), "ZoneId=3" | "ZoneId=4"))
    });
    if !marked {
        let mut stream = fs::OpenOptions::new()
            .write(true)
            .create(true)
            .truncate(true)
            .open(tag)?;
        stream.write_all(b"[ZoneTransfer]\r\nZoneId=3\r\n")?;
        stream.sync_all()?;
    }
    Ok(f)
}
#[cfg(windows)]
fn publish_new(source: &fs::File, dest: &Path) -> io::Result<()> {
    use std::os::windows::{ffi::OsStrExt, io::AsRawHandle};
    use std::{
        ffi::c_void,
        mem::{offset_of, size_of},
    };
    #[repr(C)]
    struct RenameInfo {
        replace: u32,
        root: *mut c_void,
        length: u32,
        name: [u16; 1],
    }
    #[link(name = "kernel32")]
    extern "system" {
        fn SetFileInformationByHandle(
            file: *mut c_void,
            kind: i32,
            data: *const c_void,
            size: u32,
        ) -> i32;
    }
    // FileName is a terminated UTF-16 path. FileNameLength excludes the terminator.
    let name: Vec<_> = dest.as_os_str().encode_wide().chain(Some(0)).collect();
    let bytes = offset_of!(RenameInfo, name) + name.len() * size_of::<u16>();
    let mut aligned = vec![
        0usize;
        bytes
            .max(size_of::<RenameInfo>())
            .div_ceil(size_of::<usize>())
    ];
    let data = aligned.as_mut_ptr().cast::<RenameInfo>();
    // Header is zeroed, including ReplaceIfExists; destination is absolute.
    unsafe {
        (*data).length = ((name.len() - 1) * size_of::<u16>()) as u32;
        std::ptr::copy_nonoverlapping(
            name.as_ptr(),
            std::ptr::addr_of_mut!((*data).name).cast(),
            name.len(),
        );
    }
    if unsafe { SetFileInformationByHandle(source.as_raw_handle(), 3, data.cast(), bytes as u32) }
        == 0
    {
        return Err(io::Error::last_os_error());
    }
    Ok(())
}
#[cfg(not(windows))]
fn publish_new(source: &Path, dest: &Path) -> io::Result<()> {
    fs::hard_link(source, dest)?;
    fs::remove_file(source)
}

#[derive(Deserialize)]
#[serde(tag = "action", rename_all = "lowercase")]
enum Command {
    List {
        before: String,
    },
    Folder {
        folder: String,
    },
    Prepare {
        folder: String,
        name: String,
        #[serde(default)]
        origin: String,
    },
    Complete,
    Canceled,
    Failed,
}
#[derive(Default)]
pub struct Transfers(HashMap<i64, Stage>);
impl Transfers {
    pub fn request(
        &mut self,
        db: &Connection,
        profile: &Path,
        id: i64,
        payload: &str,
    ) -> rusqlite::Result<Value> {
        let cmd: Command = serde_json::from_str(payload).map_err(|_| io_error())?;
        match cmd {
            Command::List { before } => {
                let cursor = before.parse::<i64>().map_err(|_| io_error())?;
                let mut stmt=db.prepare("SELECT id,name,state,path,size,source FROM download_records WHERE id<?1 ORDER BY id DESC LIMIT 13")?;
                let entries=stmt.query_map([cursor],|r|Ok(json!({
                    "id":r.get::<_,i64>(0)?.to_string(),"name":r.get::<_,String>(1)?,"state":r.get::<_,String>(2)?,
                    "path":r.get::<_,Option<String>>(3)?,"size":r.get::<_,i64>(4)?.to_string(),
                    "source":r.get::<_,String>(5)?
                })))?.collect::<rusqlite::Result<Vec<_>>>()?;
                let folder: Option<String> = db
                    .query_row("SELECT folder FROM download_options WHERE id=1", [], |r| {
                        r.get(0)
                    })
                    .optional()?;
                Ok(json!({"action":"list","folder":folder,"rows":entries}))
            }
            Command::Folder { folder } => {
                let path = Path::new(&folder);
                if !safe_dir(path, profile) || pin_chain(path).is_err() {
                    return Err(io_error());
                }
                db.execute("INSERT INTO download_options VALUES(1,?1) ON CONFLICT(id) DO UPDATE SET folder=excluded.folder",[&folder])?;
                Ok(json!({"action":"folder","folder":folder}))
            }
            Command::Prepare {
                folder,
                name,
                origin,
            } => {
                if self.0.contains_key(&id) || self.0.len() >= 8 {
                    return Err(io_error());
                }
                let source = source_host(&origin)?;
                let configured = db
                    .query_row("SELECT folder FROM download_options WHERE id=1", [], |r| {
                        r.get::<_, String>(0)
                    })
                    .optional()?;
                let mut stage = Stage::new(
                    Path::new(configured.as_deref().unwrap_or(&folder)),
                    &name,
                    profile,
                )
                .map_err(|_| io_error())?;
                db.execute(
                    "INSERT INTO download_records(name,state,source) VALUES(?1,'interrupted',?2)",
                    params![name, source],
                )?;
                stage.row = db.last_insert_rowid();
                let reply =
                    json!({"action":"ready","stage":stage.payload(),"row":stage.row.to_string()});
                self.0.insert(id, stage);
                Ok(reply)
            }
            Command::Complete | Command::Canceled | Command::Failed => {
                let Some(stage) = self.0.remove(&id) else {
                    return Ok(json!({"action":"finished"}));
                };
                let (state, file, diagnostic) = match cmd {
                    Command::Complete => match stage.publish() {
                        Ok(file) => ("complete", Some(file), None),
                        Err(error) => {
                            // Never log a path or a server-controlled filename.
                            let reason = error.raw_os_error().map_or_else(
                                || format!("{:?}", error.kind()),
                                |code| format!("OS {code}"),
                            );
                            ("failed", stage.retained_payload(), Some(reason))
                        }
                    },
                    Command::Canceled => ("canceled", None, None),
                    _ => ("failed", None, None),
                };
                let retained = state == "failed" && file.is_some();
                let (path, size) = file
                    .map(|(p, s)| (Some(p.to_string_lossy().into_owned()), s as i64))
                    .unwrap_or_default();
                db.execute(
                    "UPDATE download_records SET state=?1,path=?2,size=?3 WHERE id=?4",
                    params![state, path, size, stage.row],
                )?;
                Ok(
                    json!({"action":"finished","state":state,"error":diagnostic,"retained":retained}),
                )
            }
        }
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn download_origin_keeps_only_the_host() {
        assert_eq!(
            source_host("https://Example.COM:8443/a?q=1#part").unwrap(),
            "example.com"
        );
        assert_eq!(source_host("").unwrap(), "");
        for origin in [
            "https://user:pass@example.com/file",
            "file:///etc/passwd",
            "not a url",
        ] {
            assert!(source_host(origin).is_err(), "{origin}");
        }
    }

    #[test]
    fn listing_reports_the_attributed_host() {
        let directory =
            std::env::temp_dir().join(format!("nort-download-list-{}", std::process::id()));
        let _ = fs::remove_dir_all(&directory);
        let store = crate::storage::Store::open(&directory).unwrap();
        store
            .0
            .execute(
                "INSERT INTO download_records(name,state,source)
                 VALUES('a.bin','complete','a.example')",
                [],
            )
            .unwrap();
        let mut transfers = Transfers::default();
        let reply = transfers
            .request(
                &store.0,
                &directory,
                1,
                r#"{"action":"list","before":"9223372036854775807"}"#,
            )
            .unwrap();
        assert_eq!(reply["rows"][0]["source"], "a.example");
        drop(store);
        fs::remove_dir_all(&directory).unwrap();
    }

    #[test]
    fn restricts_untrusted_names() {
        for n in [
            "..",
            "x/evil",
            r"x\evil",
            "x.txt:zone",
            "COM1.txt",
            "NUL",
            "bad.url",
            "foo ",
            "file.lnk",
            "bad\u{202e}txt",
        ] {
            assert!(unsafe_name(n), "{n}");
        }
        assert!(!unsafe_name("Informe 2026.pdf"));
    }
    #[test]
    fn failed_publication_retains_known_payload_and_records_diagnostic() {
        let db = Connection::open_in_memory().unwrap();
        let tx = db.unchecked_transaction().unwrap();
        migrate(&tx).unwrap();
        tx.commit().unwrap();
        db.execute(
            "INSERT INTO download_records(name,state) VALUES('fixture.txt','interrupted')",
            [],
        )
        .unwrap();
        let root = std::env::temp_dir().join(format!("nort-retention-test-{}", std::process::id()));
        fs::create_dir(&root).unwrap();
        let directory = root.join("stage");
        fs::create_dir(&directory).unwrap();
        let stage = Stage {
            row: db.last_insert_rowid(),
            name: "fixture.txt".into(),
            folder: root.join("missing-destination"),
            directory: directory.clone(),
            guards: Vec::new(),
        };
        let payload = stage.payload();
        fs::write(&payload, b"fixture").unwrap();
        let mut transfers = Transfers::default();
        transfers.0.insert(5, stage);
        let reply = transfers
            .request(&db, &root, 5, r#"{"action":"complete"}"#)
            .unwrap();
        assert_eq!(reply["state"], "failed");
        assert_eq!(reply["retained"], true);
        let reason = reply["error"].as_str().unwrap();
        assert!(!reason.is_empty() && !reason.contains("fixture") && !reason.contains(['/', '\\']));
        let (state, path, size): (String, String, i64) = db
            .query_row("SELECT state,path,size FROM download_records", [], |r| {
                Ok((r.get(0)?, r.get(1)?, r.get(2)?))
            })
            .unwrap();
        assert_eq!(state, "failed");
        assert_eq!(Path::new(&path), payload);
        assert_eq!(size, 7);
        assert_eq!(fs::read(&payload).unwrap(), b"fixture");
        fs::remove_file(payload).unwrap();
        fs::remove_dir(directory).unwrap();
        fs::remove_dir(root).unwrap();
    }

    #[cfg(windows)]
    #[test]
    fn published_names_match_the_exact_utf16_destinations() {
        use std::{collections::BTreeSet, ffi::OsString};
        let root = std::env::temp_dir().join(format!("nort-exact-names-{}", std::process::id()));
        fs::create_dir(&root).unwrap();
        let mut expected = BTreeSet::<OsString>::new();
        // Consecutive lengths exercise every alignment of the trailing UTF-16 unit.
        for pad in 0..8 {
            let stem = format!("café-🧭-{}", "x".repeat(pad));
            let name = format!("{stem}.txt");
            for collision in [false, true] {
                let stage_dir = root.join("stage");
                fs::create_dir(&stage_dir).unwrap();
                let stage = Stage {
                    row: 1,
                    name: name.clone(),
                    directory: stage_dir,
                    folder: root.clone(),
                    guards: Vec::new(),
                };
                let content = if collision {
                    &b"second"[..]
                } else {
                    &b"first"[..]
                };
                fs::write(stage.payload(), content).unwrap();
                let (reported, _) = stage.publish().unwrap();
                drop(stage);
                let exact = if collision {
                    format!("{stem} (1).txt")
                } else {
                    name.clone()
                };
                assert_eq!(reported, root.join(&exact));
                assert_eq!(fs::read(root.join(&exact)).unwrap(), content);
                assert_eq!(fs::read(root.join(&name)).unwrap(), b"first");
                expected.insert(OsString::from(exact));
                let actual: BTreeSet<_> = fs::read_dir(&root)
                    .unwrap()
                    .map(|entry| entry.unwrap().file_name())
                    .collect();
                assert_eq!(actual, expected, "unexpected on-disk name at padding {pad}");
            }
        }
        for name in expected {
            fs::remove_file(root.join(name)).unwrap();
        }
        fs::remove_dir(root).unwrap();
    }

    #[test]
    fn publication_does_not_replace_existing_files() {
        let root = std::env::temp_dir().join(format!("nort-transfer-test-{}", std::process::id()));
        fs::create_dir(&root).unwrap();
        let folder = root.join("Downloads");
        fs::create_dir(&folder).unwrap();
        // Exercise the same publish path; test fixtures may live under LocalAppData.
        let work = folder.join("stage");
        fs::create_dir(&work).unwrap();
        let stage = Stage {
            row: 1,
            name: "file.txt".into(),
            directory: work,
            folder: folder.clone(),
            guards: Vec::new(),
        };
        fs::write(folder.join("file.txt"), b"existing").unwrap();
        fs::write(stage.payload(), b"download").unwrap();
        let (saved, size) = stage.publish().unwrap();
        assert_eq!(size, 8);
        assert_eq!(saved.file_name().unwrap(), "file (1).txt");
        assert_eq!(fs::read(folder.join("file.txt")).unwrap(), b"existing");
        assert_eq!(fs::read(&saved).unwrap(), b"download");
        drop(stage);
        fs::remove_file(saved).unwrap();
        fs::remove_file(folder.join("file.txt")).unwrap();
        fs::remove_dir(folder).unwrap();
        fs::remove_dir(root).unwrap();
    }
}
