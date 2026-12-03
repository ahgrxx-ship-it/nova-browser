//! Read explicitly selected Netscape HTML or Chrome Bookmarks JSON files.
//! No renderer, script, network fetch, or browser-profile discovery participates.
use crate::storage::{safe_title, web_address, Store};
use rusqlite::{params, Error, Result};
use serde::Serialize;
use std::{fs::File, io::Read, path::Path};

const MAX_BYTES: u64 = 4 * 1024 * 1024;
const MAX_ITEMS: usize = 2000;

#[derive(Serialize)]
pub struct Bookmark {
    pub folder: Vec<String>,
    pub title: String,
    pub url: String,
}
#[derive(Default, Serialize)]
pub struct Preview {
    pub items: Vec<Bookmark>,
    pub skipped: usize,
}
fn decode(s: &str) -> String {
    s.replace("&lt;", "<")
        .replace("&gt;", ">")
        .replace("&quot;", "\"")
        .replace("&#39;", "'")
        .replace("&amp;", "&")
}
pub fn read(path: &Path) -> Result<Preview> {
    if !path.is_absolute() {
        return Err(Error::InvalidQuery);
    }
    #[cfg(windows)]
    if !matches!(path.components().next(), Some(std::path::Component::Prefix(p)) if matches!(p.kind(), std::path::Prefix::Disk(_)))
    {
        return Err(Error::InvalidQuery);
    }
    let file = File::open(path).map_err(|_| Error::InvalidQuery)?;
    if !file
        .metadata()
        .is_ok_and(|m| m.is_file() && m.len() <= MAX_BYTES)
    {
        return Err(Error::InvalidQuery);
    }
    let mut input = String::new();
    file.take(MAX_BYTES + 1)
        .read_to_string(&mut input)
        .map_err(|_| Error::InvalidQuery)?;
    if input.len() as u64 > MAX_BYTES {
        return Err(Error::InvalidQuery);
    }
    parse(&input)
}
fn importable_url(url: &str) -> bool {
    if url.len() > 8192 || !web_address(url) || url.contains(['<', '>', '"']) {
        return false;
    }
    let authority = url
        .split_once("://")
        .unwrap()
        .1
        .split(['/', '?', '#'])
        .next()
        .unwrap();
    let (host, port) = if let Some(ip) = authority.strip_prefix('[') {
        let Some((ip, rest)) = ip.split_once(']') else {
            return false;
        };
        if ip.parse::<std::net::Ipv6Addr>().is_err() {
            return false;
        }
        (ip, rest)
    } else {
        let end = authority.find(':').unwrap_or(authority.len());
        let host = &authority[..end];
        if host.is_empty()
            || !host.trim_end_matches('.').split('.').all(|label| {
                !label.is_empty()
                    && label.len() <= 63
                    && label
                        .bytes()
                        .all(|c| c.is_ascii_alphanumeric() || c == b'-')
            })
        {
            return false;
        }
        (host, &authority[end..])
    };
    !host
        .trim_end_matches('.')
        .eq_ignore_ascii_case("nort.invalid")
        && (port.is_empty()
            || port.strip_prefix(':').is_some_and(|p| {
                !p.is_empty() && p.bytes().all(|c| c.is_ascii_digit()) && p.parse::<u16>().is_ok()
            }))
}
fn parse(input: &str) -> Result<Preview> {
    let input = input.trim_start_matches('\u{feff}').trim_start();
    if input.starts_with('{') {
        return parse_chrome_json(input);
    }
    let mut lines = input.trim_start_matches('\u{feff}').lines().map(str::trim);
    if lines.next() != Some("<!DOCTYPE NETSCAPE-Bookmark-file-1>") {
        return Err(Error::InvalidQuery);
    }
    let mut result = Preview::default();
    // Bookmark folder stacks are shallow (parser caps depth at 32); a small
    // reservation covers realistic files without over-allocating.
    let mut folders: Vec<String> = Vec::with_capacity(4);
    let mut folder = None;
    let mut depth = 0usize;
    let mut finished = false;
    for line in lines {
        if line == "<DL><p>" {
            if finished || depth >= 32 {
                return Err(Error::InvalidQuery);
            }
            if depth > 0 {
                folders.push(folder.take().ok_or(Error::InvalidQuery)?);
            }
            depth += 1;
        } else if line == "</DL><p>" {
            depth = depth.checked_sub(1).ok_or(Error::InvalidQuery)?;
            if depth == 0 {
                finished = true;
            } else {
                folders.pop();
            }
        } else if line.starts_with("<DT><H3") {
            if depth == 0 || folder.is_some() {
                return Err(Error::InvalidQuery);
            }
            let (_, text) = line
                .split_once('>')
                .and_then(|(_, h)| h.split_once('>'))
                .ok_or(Error::InvalidQuery)?;
            folder = Some(safe_title(&decode(
                text.strip_suffix("</H3>").ok_or(Error::InvalidQuery)?,
            )));
        } else if let Some(link) = line.strip_prefix("<DT><A HREF=\"") {
            if depth == 0 || folder.is_some() || result.items.len() + result.skipped >= MAX_ITEMS {
                return Err(Error::InvalidQuery);
            }
            let (url, rest) = link.split_once('"').ok_or(Error::InvalidQuery)?;
            let (_, text) = rest.split_once('>').ok_or(Error::InvalidQuery)?;
            let title = safe_title(&decode(
                text.strip_suffix("</A>").ok_or(Error::InvalidQuery)?,
            ));
            let url = decode(url);
            if !importable_url(&url) {
                result.skipped += 1;
                continue;
            }
            result.items.push(Bookmark {
                folder: folders.clone(),
                title,
                url,
            });
        } else if line.starts_with("<DT>") {
            return Err(Error::InvalidQuery);
        }
    }
    if !finished || depth != 0 || folder.is_some() {
        return Err(Error::InvalidQuery);
    }
    Ok(result)
}

fn parse_chrome_json(input: &str) -> Result<Preview> {
    let document: serde_json::Value =
        serde_json::from_str(input).map_err(|_| Error::InvalidQuery)?;
    if document.get("version").and_then(|v| v.as_u64()) != Some(1) {
        return Err(Error::InvalidQuery);
    }
    let roots = document
        .get("roots")
        .and_then(|v| v.as_object())
        .ok_or(Error::InvalidQuery)?;
    let mut preview = Preview::default();
    let mut visited = 0;
    for key in ["bookmark_bar", "other", "synced"] {
        if let Some(root) = roots.get(key) {
            chrome_node(root, &mut Vec::new(), &mut preview, &mut visited)?;
        }
    }
    if visited == 0 {
        return Err(Error::InvalidQuery);
    }
    Ok(preview)
}

fn chrome_node(
    node: &serde_json::Value,
    folders: &mut Vec<String>,
    preview: &mut Preview,
    visited: &mut usize,
) -> Result<()> {
    // Count folders too, so empty or malformed trees cannot bypass the bound.
    *visited += 1;
    if *visited > MAX_ITEMS || folders.len() >= 32 {
        return Err(Error::InvalidQuery);
    }
    let name = node
        .get("name")
        .and_then(|v| v.as_str())
        .ok_or(Error::InvalidQuery)?;
    match node.get("type").and_then(|v| v.as_str()) {
        Some("folder") => {
            let children = node
                .get("children")
                .and_then(|v| v.as_array())
                .ok_or(Error::InvalidQuery)?;
            folders.push(safe_title(name));
            for child in children {
                chrome_node(child, folders, preview, visited)?;
            }
            folders.pop();
        }
        Some("url") => {
            let url = node
                .get("url")
                .and_then(|v| v.as_str())
                .ok_or(Error::InvalidQuery)?;
            if importable_url(url) {
                preview.items.push(Bookmark {
                    folder: folders.clone(),
                    title: safe_title(name),
                    url: url.to_owned(),
                });
            } else {
                preview.skipped += 1;
            }
        }
        _ => return Err(Error::InvalidQuery),
    }
    Ok(())
}
pub fn apply(store: &mut Store, preview: &Preview, selection: &[usize]) -> Result<usize> {
    if selection.len() > preview.items.len() {
        return Err(Error::InvalidQuery);
    }
    let tx = store.0.transaction()?;
    let mut added = 0;
    for index in selection {
        let b = preview.items.get(*index).ok_or(Error::InvalidQuery)?;
        added += tx.execute(
            "INSERT INTO bookmarks(url,title,folder,host)
             VALUES(?1,?2,?3,?4) ON CONFLICT(url) DO NOTHING",
            params![
                b.url,
                b.title,
                serde_json::to_string(&b.folder).map_err(|_| Error::InvalidQuery)?,
                crate::privacy::host_of(&b.url).unwrap_or_default()
            ],
        )?;
    }
    tx.commit()?;
    Ok(added)
}
#[cfg(test)]
mod tests {
    use super::*;
    const HTML: &str = "<!DOCTYPE NETSCAPE-Bookmark-file-1>\n<DL><p>\n<DT><H3>Work</H3>\n<DL><p>\n<DT><A HREF=\"https://example.org/\">One &amp; Two</A>\n<DT><A HREF=\"file:///x\">Skip</A>\n</DL><p>\n</DL><p>";
    #[test]
    fn chrome_json_preserves_folders_and_urls_and_filters_private_schemes() {
        let input = r#"{"version":1,"roots":{"bookmark_bar":{"type":"folder","name":"Bookmarks bar","children":[{"type":"folder","name":"Work","children":[{"type":"url","name":"Docs","url":"https://example.org/?view=2#section"},{"type":"url","name":"Local","url":"file:///private.txt"}]}]}}}"#;
        let preview = parse(input).unwrap();
        assert_eq!(preview.items.len(), 1);
        assert_eq!(preview.skipped, 1);
        assert_eq!(preview.items[0].folder, ["Bookmarks bar", "Work"]);
        assert_eq!(preview.items[0].url, "https://example.org/?view=2#section");
    }
    #[test]
    fn chrome_json_rejects_unknown_schema_and_excessive_tree() {
        assert!(parse(r#"{"version":2,"roots":{}}"#).is_err());
        assert!(
            parse(r#"{"version":1,"roots":{"other":{"type":"folder","name":"Other"}}}"#).is_err()
        );
        assert!(
            parse(r#"{"version":1,"roots":{"other":{"type":"url","name":"Incomplete"}}}"#).is_err()
        );
        let mut node = serde_json::json!({"type":"url","name":"Page","url":"https://example.org/"});
        for _ in 0..33 {
            node = serde_json::json!({"type":"folder","name":"Folder","children":[node]});
        }
        let document = serde_json::json!({"version":1,"roots":{"other":node}});
        assert!(parse(&document.to_string()).is_err());
    }
    #[test]
    fn chrome_json_import_is_transactional_and_survives_reopen() {
        let path = std::env::temp_dir().join(format!(
            "nort-import-{}-{}.sqlite",
            std::process::id(),
            std::time::SystemTime::now()
                .duration_since(std::time::UNIX_EPOCH)
                .unwrap()
                .as_nanos()
        ));
        let preview = parse(r#"{"version":1,"roots":{"other":{"type":"folder","name":"Other","children":[{"type":"url","name":"Synthetic page","url":"https://example.org/"},{"type":"url","name":"Second page","url":"https://example.net/"}]}}}"#).unwrap();
        {
            let mut store = Store(rusqlite::Connection::open(&path).unwrap());
            store
                .0
                .execute_batch(
                "CREATE TABLE bookmarks(url TEXT UNIQUE,title TEXT,folder TEXT,host TEXT NOT NULL DEFAULT '')",
            )
                .unwrap();
            assert!(apply(&mut store, &preview, &[0, 5]).is_err());
            assert_eq!(
                store
                    .0
                    .query_row("SELECT count(*) FROM bookmarks", [], |r| r.get::<_, i64>(0))
                    .unwrap(),
                0
            );
            assert_eq!(apply(&mut store, &preview, &[0]).unwrap(), 1);
            assert_eq!(apply(&mut store, &preview, &[0]).unwrap(), 0);
        }
        let connection = rusqlite::Connection::open(&path).unwrap();
        assert_eq!(
            connection
                .query_row("SELECT url FROM bookmarks", [], |r| r.get::<_, String>(0))
                .unwrap(),
            "https://example.org/"
        );
        drop(connection);
        std::fs::remove_file(path).unwrap();
    }
    #[test]
    fn exported_tree_requires_balanced_input() {
        let parsed = parse(HTML).unwrap();
        assert_eq!(parsed.items[0].folder, ["Work"]);
        assert_eq!(parsed.items[0].title, "One & Two");
        assert_eq!(parsed.skipped, 1);
        assert!(parse(&HTML[..HTML.len() - 8]).is_err());
        assert!(parse("<html></html>").is_err());
    }
    #[test]
    fn import_urls_require_a_valid_external_authority() {
        for u in [
            "https://nort.invalid./",
            "https://%6eort.invalid/",
            "https://example.org:abc/",
            "http://[bad]/",
        ] {
            assert!(!importable_url(u));
        }
        assert!(importable_url("https://[::1]:8443/path"));
    }
    #[test]
    fn preview_cancel_duplicate_and_rollback() {
        let mut store = Store(rusqlite::Connection::open_in_memory().unwrap());
        store
            .0
            .execute_batch(
                "CREATE TABLE bookmarks(url TEXT UNIQUE,title TEXT,folder TEXT,host TEXT NOT NULL DEFAULT '')",
            )
            .unwrap();
        let p = parse(HTML).unwrap();
        assert_eq!(apply(&mut store, &p, &[]).unwrap(), 0);
        assert!(apply(&mut store, &p, &[1]).is_err());
        assert_eq!(apply(&mut store, &p, &[0]).unwrap(), 1);
        assert_eq!(apply(&mut store, &p, &[0]).unwrap(), 0);
    }
}

/// Export a consistent snapshot in bounded pages. A destination must be a new
/// local HTML file; keep all ancestor directory handles pinned against renames.
pub fn export(
    db: &mut rusqlite::Connection,
    profile: &Path,
    path: &Path,
) -> Result<(usize, usize)> {
    use std::io::Write;
    let parent = path.parent().ok_or(Error::InvalidQuery)?;
    let name = path
        .file_name()
        .and_then(|s| s.to_str())
        .ok_or(Error::InvalidQuery)?;
    if !path
        .extension()
        .and_then(|s| s.to_str())
        .is_some_and(|s| s.eq_ignore_ascii_case("html"))
        || crate::downloads::unsafe_name(name)
        || !crate::downloads::safe_dir(parent, profile)
    {
        return Err(Error::InvalidQuery);
    }
    let _guards = crate::downloads::pin_chain(parent).map_err(|_| Error::InvalidQuery)?;
    if !crate::downloads::safe_dir(parent, profile) {
        return Err(Error::InvalidQuery);
    }
    let tx = db.transaction()?;
    let mut options = std::fs::OpenOptions::new();
    options.write(true).create_new(true);
    #[cfg(windows)]
    {
        use std::os::windows::fs::OpenOptionsExt;
        options.share_mode(1).custom_flags(0x00200000);
    }
    #[cfg(unix)]
    {
        use std::os::unix::fs::OpenOptionsExt;
        options.mode(0o600);
    }
    let file = options.open(path).map_err(|_| Error::InvalidQuery)?;
    let mut writer = std::io::BufWriter::new(file);
    let escape = |text: &str| {
        text.replace('&', "&amp;")
            .replace('<', "&lt;")
            .replace('>', "&gt;")
            .replace('"', "&quot;")
            .replace('\'', "&#39;")
    };
    let failure = |_| Error::InvalidQuery;
    writeln!(writer,"<!DOCTYPE NETSCAPE-Bookmark-file-1>\n<META HTTP-EQUIV=\"Content-Type\" CONTENT=\"text/html; charset=UTF-8\">\n<TITLE>NORT Favorites</TITLE>\n<H1>NORT Favorites</H1>\n<DL><p>").map_err(failure)?;
    let (mut cursor, mut added, mut skipped) = (0i64, 0usize, 0usize);
    loop {
        let page = {
            let mut statement=tx.prepare("SELECT id,substr(url,1,8193),substr(title,1,1024),substr(folder,1,16384) FROM bookmarks WHERE id>?1 ORDER BY id LIMIT 64")?;
            let rows = statement.query_map([cursor], |r| {
                Ok((
                    r.get::<_, i64>(0)?,
                    r.get::<_, String>(1)?,
                    r.get::<_, String>(2)?,
                    r.get::<_, String>(3)?,
                ))
            })?;
            rows.collect::<Result<Vec<_>>>()?
        };
        if page.is_empty() {
            break;
        }
        for (id, url, title, folder) in page {
            cursor = id;
            let folders = serde_json::from_str::<Vec<String>>(&folder);
            let Ok(folders) = folders else {
                skipped += 1;
                continue;
            };
            if !web_address(&url) || folders.len() > 31 {
                skipped += 1;
                continue;
            }
            for name in &folders {
                writeln!(
                    writer,
                    "<DT><H3>{}</H3>\n<DL><p>",
                    escape(&safe_title(name))
                )
                .map_err(failure)?;
            }
            writeln!(
                writer,
                "<DT><A HREF=\"{}\">{}</A>",
                escape(&url),
                escape(&safe_title(&title))
            )
            .map_err(failure)?;
            for _ in &folders {
                writeln!(writer, "</DL><p>").map_err(failure)?;
            }
            added += 1;
        }
    }
    writeln!(writer, "</DL><p>").map_err(failure)?;
    writer.flush().map_err(failure)?;
    writer.get_ref().sync_all().map_err(failure)?;
    tx.commit()?;
    Ok((added, skipped))
}
#[cfg(test)]
mod export_tests {
    use super::*;
    #[test]
    fn html_round_trip_retains_folders_query_and_fragment_without_overwrite() {
        let root = std::env::current_dir()
            .unwrap()
            .join("target")
            .join(format!(
                "nort-export-{}-{}",
                std::process::id(),
                std::time::SystemTime::now()
                    .duration_since(std::time::UNIX_EPOCH)
                    .unwrap()
                    .as_nanos()
            ));
        let profile = root.join("profile");
        let exports = root.join("exports");
        std::fs::create_dir_all(&exports).unwrap();
        let mut store = Store::open(&profile).unwrap();
        let url = "https://example.org/?q=Rust&view=2#section";
        store
            .0
            .execute(
                "INSERT INTO bookmarks(url,title,folder)VALUES(?1,?2,?3)",
                params![
                    url,
                    "One <two> & \"quoted\"",
                    r#"["Work & Reading","Child"]"#
                ],
            )
            .unwrap();
        let target = exports.join("favorites.html");
        store
            .0
            .execute(
                "INSERT INTO bookmarks(url,title,folder)VALUES(?1,'omit','[]')",
                ["https://example.org/?access_token=NEVER_EXPORT"],
            )
            .unwrap();
        assert_eq!(export(&mut store.0, &profile, &target).unwrap(), (1, 1));
        let parsed = read(&target).unwrap();
        assert_eq!(parsed.items[0].url, url);
        assert_eq!(parsed.items[0].folder, ["Work & Reading", "Child"]);
        let before = std::fs::read(&target).unwrap();
        assert!(!String::from_utf8_lossy(&before).contains("NEVER_EXPORT"));
        assert!(export(&mut store.0, &profile, &target).is_err());
        assert_eq!(std::fs::read(&target).unwrap(), before);
        assert!(export(&mut store.0, &profile, &profile.join("wrong.html")).is_err());
        assert!(export(&mut store.0, &profile, &exports.join("wrong.exe")).is_err());
        // Fixture remains local for inspection; no recursive delete of a computed path.
    }
}
