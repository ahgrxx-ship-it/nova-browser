//! Read only Chrome's line-oriented Netscape export. No HTML renderer, script,
//! network fetch, or browser-profile discovery participates in migration.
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
    let authority = url.split_once("://").unwrap().1.split('/').next().unwrap();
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
    let mut lines = input.trim_start_matches('\u{feff}').lines().map(str::trim);
    if lines.next() != Some("<!DOCTYPE NETSCAPE-Bookmark-file-1>") {
        return Err(Error::InvalidQuery);
    }
    let mut result = Preview::default();
    let mut folders = Vec::new();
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
pub fn apply(store: &mut Store, preview: &Preview, selection: &[usize]) -> Result<usize> {
    if selection.len() > preview.items.len() {
        return Err(Error::InvalidQuery);
    }
    let tx = store.0.transaction()?;
    let mut added = 0;
    for index in selection {
        let b = preview.items.get(*index).ok_or(Error::InvalidQuery)?;
        added += tx.execute(
            "INSERT INTO bookmarks(url,title,folder) VALUES(?1,?2,?3) ON CONFLICT(url) DO NOTHING",
            params![
                b.url,
                b.title,
                serde_json::to_string(&b.folder).map_err(|_| Error::InvalidQuery)?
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
            .execute_batch("CREATE TABLE bookmarks(url TEXT UNIQUE,title TEXT,folder TEXT)")
            .unwrap();
        let p = parse(HTML).unwrap();
        assert_eq!(apply(&mut store, &p, &[]).unwrap(), 0);
        assert!(apply(&mut store, &p, &[1]).is_err());
        assert_eq!(apply(&mut store, &p, &[0]).unwrap(), 1);
        assert_eq!(apply(&mut store, &p, &[0]).unwrap(), 0);
    }
}
