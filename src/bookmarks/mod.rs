//! Netscape bookmark file import/export.
//!
//! Only `http` and `https` URLs are accepted in both directions; script and
//! data URLs are skipped instead of being imported or re-exported.

use std::fmt::Write as _;

pub const MAX_BOOKMARKS: usize = 10_000;
pub const MAX_IMPORT_BYTES: usize = 32 * 1024 * 1024;
pub const MAX_URL_BYTES: usize = 2048;
const MAX_TITLE_CHARS: usize = 512;

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Bookmark {
    pub title: String,
    pub url: String,
    pub folder: Option<String>,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct ImportReport {
    pub bookmarks: Vec<Bookmark>,
    pub skipped: usize,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum BookmarkError {
    Malformed,
    TooLarge,
}

/// Parses a Netscape/Chrome/Firefox bookmark HTML export.
pub fn parse_netscape_html(input: &str) -> Result<ImportReport, BookmarkError> {
    if input.len() > MAX_IMPORT_BYTES {
        return Err(BookmarkError::TooLarge);
    }
    let lower = input.to_ascii_lowercase();
    let mut folders: Vec<String> = Vec::new();
    let mut pending_folder: Option<String> = None;
    let mut bookmarks: Vec<Bookmark> = Vec::new();
    let mut skipped = 0usize;
    let mut cursor = 0usize;

    while let Some(offset) = lower[cursor..].find('<') {
        let tag_start = cursor + offset;
        let Some(end_offset) = lower[tag_start..].find('>') else {
            return Err(BookmarkError::Malformed);
        };
        let tag_end = tag_start + end_offset;
        let raw_tag = &input[tag_start + 1..tag_end];
        let lower_tag = &lower[tag_start + 1..tag_end];
        let closing = lower_tag.starts_with('/');
        let body = lower_tag.trim_start_matches('/');
        let name_end = body
            .find(|c: char| c.is_ascii_whitespace() || c == '/')
            .unwrap_or(body.len());
        let name = &body[..name_end];
        cursor = tag_end + 1;

        match name {
            "dl" => {
                if closing {
                    folders.pop();
                } else if let Some(folder) = pending_folder.take() {
                    folders.push(folder);
                }
            }
            "h3" if !closing => {
                if let Some(close_offset) = lower[cursor..].find("</h3>") {
                    pending_folder = Some(clean_text(&input[cursor..cursor + close_offset]));
                    cursor += close_offset + "</h3>".len();
                }
            }
            "a" if !closing => {
                let Some(href) = attribute(raw_tag, "href") else {
                    continue;
                };
                let href = decode_entities(&href);
                let (title, next_cursor) = match lower[cursor..].find("</a>") {
                    Some(close_offset) => (
                        clean_text(&input[cursor..cursor + close_offset]),
                        cursor + close_offset + "</a>".len(),
                    ),
                    None => (String::new(), cursor),
                };
                cursor = next_cursor;
                match validate_bookmark_url(&href) {
                    Some(url) if bookmarks.len() < MAX_BOOKMARKS => {
                        let title = if title.is_empty() {
                            fallback_title(&url)
                        } else {
                            title
                        };
                        bookmarks.push(Bookmark {
                            title,
                            url,
                            folder: folders.last().cloned(),
                        });
                    }
                    _ => skipped += 1,
                }
            }
            _ => {}
        }
    }

    Ok(ImportReport { bookmarks, skipped })
}

/// Serialises bookmarks to the Netscape bookmark format accepted by Chrome,
/// Edge, Firefox and NORT. Invalid URLs are omitted.
pub fn export_netscape_html(bookmarks: &[Bookmark]) -> String {
    let mut folders: Vec<(String, Vec<(String, String)>)> = Vec::new();
    for bookmark in bookmarks.iter().take(MAX_BOOKMARKS) {
        let Some(url) = validate_bookmark_url(&bookmark.url) else {
            continue;
        };
        let folder = bookmark
            .folder
            .as_deref()
            .map(clean_text)
            .unwrap_or_default();
        let title = if bookmark.title.trim().is_empty() {
            fallback_title(&url)
        } else {
            clean_text(&bookmark.title)
        };
        match folders.iter_mut().find(|(name, _)| *name == folder) {
            Some((_, items)) => items.push((title, url)),
            None => folders.push((folder, vec![(title, url)])),
        }
    }

    let mut out = String::from(
        "<!DOCTYPE NETSCAPE-Bookmark-file-1>\n\
         <!-- This is an automatically generated file. -->\n\
         <META HTTP-EQUIV=\"Content-Type\" CONTENT=\"text/html; charset=UTF-8\">\n\
         <TITLE>Bookmarks</TITLE>\n\
         <H1>Bookmarks</H1>\n\
         <DL><p>\n",
    );
    for (folder, items) in &folders {
        if folder.is_empty() {
            write_items(&mut out, items, 4);
        } else {
            let _ = writeln!(out, "    <DT><H3>{}</H3>", escape_html(folder));
            out.push_str("    <DL><p>\n");
            write_items(&mut out, items, 8);
            out.push_str("    </DL><p>\n");
        }
    }
    out.push_str("</DL><p>\n");
    out
}

fn write_items(out: &mut String, items: &[(String, String)], indent: usize) {
    let pad = " ".repeat(indent);
    for (title, url) in items {
        let _ = writeln!(
            out,
            "{pad}<DT><A HREF=\"{}\">{}</A>",
            escape_html(url),
            escape_html(title)
        );
    }
}

fn attribute(tag: &str, name: &str) -> Option<String> {
    let lower = tag.to_ascii_lowercase();
    let mut search_from = 0;
    while let Some(found) = lower[search_from..].find(name) {
        let at = search_from + found;
        let after = at + name.len();
        let starts_ok = at == 0 || lower.as_bytes()[at - 1].is_ascii_whitespace();
        let mut index = after;
        while index < lower.len() && lower.as_bytes()[index].is_ascii_whitespace() {
            index += 1;
        }
        if starts_ok && index < lower.len() && lower.as_bytes()[index] == b'=' {
            index += 1;
            while index < lower.len() && lower.as_bytes()[index].is_ascii_whitespace() {
                index += 1;
            }
            if index >= lower.len() {
                return None;
            }
            let quote = lower.as_bytes()[index];
            if quote == b'"' || quote == b'\'' {
                let rest = &tag[index + 1..];
                let close = rest.find(quote as char)?;
                return Some(rest[..close].trim().to_owned());
            }
            let rest = &tag[index..];
            let end = rest
                .find(|c: char| c.is_ascii_whitespace())
                .unwrap_or(rest.len());
            return Some(rest[..end].trim().to_owned());
        }
        search_from = after;
        if search_from >= lower.len() {
            break;
        }
    }
    None
}

fn validate_bookmark_url(input: &str) -> Option<String> {
    let value = input.trim();
    if value.is_empty()
        || value.len() > MAX_URL_BYTES
        || value.chars().any(char::is_control)
        || value.chars().any(char::is_whitespace)
    {
        return None;
    }
    let scheme_end = value.find(':')?;
    let scheme = &value[..scheme_end];
    if scheme.is_empty()
        || !scheme
            .bytes()
            .all(|b| b.is_ascii_alphanumeric() || b == b'+' || b == b'-' || b == b'.')
    {
        return None;
    }
    match scheme.to_ascii_lowercase().as_str() {
        "http" | "https" => Some(value.to_owned()),
        _ => None,
    }
}

fn fallback_title(url: &str) -> String {
    let without_scheme = url.split_once("://").map(|(_, rest)| rest).unwrap_or(url);
    let host = without_scheme
        .split(['/', '?', '#'])
        .next()
        .unwrap_or("")
        .trim_start_matches("www.");
    let host: String = host.chars().take(MAX_TITLE_CHARS).collect();
    if host.is_empty() {
        "Bookmark".to_owned()
    } else {
        host
    }
}

fn clean_text(input: &str) -> String {
    let decoded = decode_entities(input);
    let collapsed = decoded.split_whitespace().collect::<Vec<_>>().join(" ");
    collapsed.chars().take(MAX_TITLE_CHARS).collect()
}

fn escape_html(text: &str) -> String {
    let mut out = String::with_capacity(text.len());
    for c in text.chars() {
        match c {
            '&' => out.push_str("&amp;"),
            '<' => out.push_str("&lt;"),
            '>' => out.push_str("&gt;"),
            '"' => out.push_str("&quot;"),
            '\'' => out.push_str("&#39;"),
            c if c.is_control() => {}
            c => out.push(c),
        }
    }
    out
}

fn decode_entities(input: &str) -> String {
    let mut out = String::with_capacity(input.len());
    let mut rest = input;
    while let Some(position) = rest.find('&') {
        out.push_str(&rest[..position]);
        let candidate = &rest[position..];
        if let Some(semi) = candidate.find(';') {
            if semi <= 10 {
                let entity = &candidate[1..semi];
                let replacement = match entity {
                    "amp" => Some('&'),
                    "lt" => Some('<'),
                    "gt" => Some('>'),
                    "quot" => Some('"'),
                    "apos" => Some('\''),
                    "nbsp" => Some(' '),
                    _ => None,
                };
                if let Some(value) = replacement {
                    out.push(value);
                    rest = &candidate[semi + 1..];
                    continue;
                }
                if let Some(code) = entity.strip_prefix('#') {
                    let parsed = match code.strip_prefix('x').or_else(|| code.strip_prefix('X')) {
                        Some(hex) => u32::from_str_radix(hex, 16).ok(),
                        None => code.parse::<u32>().ok(),
                    };
                    if let Some(value) = parsed.and_then(char::from_u32) {
                        out.push(value);
                        rest = &candidate[semi + 1..];
                        continue;
                    }
                }
            }
        }
        out.push('&');
        rest = &candidate[1..];
    }
    out.push_str(rest);
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    const SAMPLE: &str = r#"<!DOCTYPE NETSCAPE-Bookmark-file-1>
<DL><p>
    <DT><A HREF="https://example.com" ADD_DATE="1">Example &amp; Co</A>
    <DT><H3>Work</H3>
    <DL><p>
        <DT><A HREF="https://docs.example.com/a?b=1&amp;c=2">Docs &lt;beta&gt;</A>
        <DT><A HREF="javascript:alert(1)">Bad</A>
        <DT><A HREF="https://tracker.example.net">No title&#39;s here</A>
    </DL><p>
    <DT><A HREF="https://news.example.org">News</A>
</DL><p>
"#;

    fn bookmark(title: &str, url: &str, folder: Option<&str>) -> Bookmark {
        Bookmark {
            title: title.to_owned(),
            url: url.to_owned(),
            folder: folder.map(str::to_owned),
        }
    }

    #[test]
    fn imports_folders_entities_and_skips_scripts() {
        let report = parse_netscape_html(SAMPLE).unwrap();
        assert_eq!(report.skipped, 1);
        assert_eq!(
            report.bookmarks,
            vec![
                bookmark("Example & Co", "https://example.com", None),
                bookmark(
                    "Docs <beta>",
                    "https://docs.example.com/a?b=1&c=2",
                    Some("Work")
                ),
                bookmark(
                    "No title's here",
                    "https://tracker.example.net",
                    Some("Work")
                ),
                bookmark("News", "https://news.example.org", None),
            ]
        );
    }

    #[test]
    fn round_trips_exported_bookmarks() {
        let original = vec![
            bookmark("Example", "https://example.com/?a=1&b=2", None),
            bookmark("Q&A \"quoted\"", "https://example.org/q", Some("Work")),
            bookmark("", "https://www.fallback.example/path", Some("Work")),
        ];
        let exported = export_netscape_html(&original);
        let report = parse_netscape_html(&exported).unwrap();
        assert_eq!(report.skipped, 0);
        assert_eq!(report.bookmarks.len(), 3);
        assert_eq!(report.bookmarks[0], original[0]);
        assert_eq!(report.bookmarks[1], original[1]);
        assert_eq!(
            report.bookmarks[2],
            bookmark(
                "fallback.example",
                "https://www.fallback.example/path",
                Some("Work")
            )
        );
    }

    #[test]
    fn export_omits_unsafe_urls() {
        let exported = export_netscape_html(&[
            bookmark("Script", "javascript:alert(1)", None),
            bookmark("Data", "data:text/html,hi", None),
            bookmark("Ok", "https://example.com", None),
        ]);
        assert!(!exported.contains("javascript:"));
        assert!(!exported.contains("data:text"));
        assert!(exported.contains("https://example.com"));
    }

    #[test]
    fn rejects_unterminated_markup() {
        assert_eq!(
            parse_netscape_html("<DL><p><DT><A HREF=\"https://example.com"),
            Err(BookmarkError::Malformed)
        );
    }

    #[test]
    fn rejects_oversized_input() {
        let huge = "a".repeat(MAX_IMPORT_BYTES + 1);
        assert_eq!(parse_netscape_html(&huge), Err(BookmarkError::TooLarge));
    }

    #[test]
    fn handles_empty_and_unquoted_attributes() {
        let report =
            parse_netscape_html("<DL><p><DT><A HREF=https://example.com>Plain</A></DL>").unwrap();
        assert_eq!(report.bookmarks.len(), 1);
        assert_eq!(report.bookmarks[0].url, "https://example.com");
        assert_eq!(report.bookmarks[0].title, "Plain");
    }

    #[test]
    fn control_characters_in_urls_are_skipped() {
        let report =
            parse_netscape_html("<DL><p><DT><A HREF=\"https://example.com/a\tb\">Bad</A></DL>")
                .unwrap();
        assert!(report.bookmarks.is_empty());
        assert_eq!(report.skipped, 1);
    }

    #[test]
    fn escapes_markup_on_export() {
        let exported = export_netscape_html(&[bookmark(
            "<b>Title</b> & more",
            "https://example.com/?a=1&b=2",
            Some("A<B"),
        )]);
        assert!(exported.contains("&lt;b&gt;Title&lt;/b&gt; &amp; more"));
        assert!(exported.contains("HREF=\"https://example.com/?a=1&amp;b=2\""));
        assert!(exported.contains("<H3>A&lt;B</H3>"));
    }
}
