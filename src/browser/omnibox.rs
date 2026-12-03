//! Offline address/search routing. CEF still performs final URL parsing.
use super::navigation::NavigationTarget;
use std::net::IpAddr;

const MAX_INPUT: usize = 16 * 1024;

pub fn resolve(input: &str, google: bool) -> Result<String, &'static str> {
    if input.len() > MAX_INPUT
        || input.chars().any(|c| matches!(c, '\u{200e}' | '\u{200f}' | '\u{202a}'..='\u{202e}' | '\u{2066}'..='\u{2069}'))
    {
        return Err("invalid address input");
    }
    let target = NavigationTarget::parse(input)?;
    let value = target.as_str();
    let lower = value.to_ascii_lowercase();
    match lower.as_str() {
        "nort://home" | "nort://home/" => return Ok("https://nort.invalid/".into()),
        "chrome://sandbox" | "chrome://sandbox/" => return Ok("chrome://sandbox/".into()),
        "chrome://process-internals" | "chrome://process-internals/" => {
            return Ok("chrome://process-internals/".into())
        }
        "chrome://gpu" | "chrome://gpu/" => return Ok("chrome://gpu/".into()),
        _ => {}
    }
    if value.starts_with(['\\', '/'])
        || (value.as_bytes().get(1) == Some(&b':') && value.as_bytes()[0].is_ascii_alphabetic())
    {
        return Err("local paths require an explicit file-opening action");
    }
    if let Some((scheme, rest)) = value.split_once("://") {
        if scheme.bytes().enumerate().all(|(i, b)| {
            b.is_ascii_alphabetic() || (i > 0 && (b.is_ascii_digit() || b"+.-".contains(&b)))
        }) {
            if !matches!(scheme.to_ascii_lowercase().as_str(), "http" | "https")
                || value.contains('\\')
            {
                return Err("unsupported navigation scheme");
            }
            let authority = rest.split(['/', '?', '#']).next().unwrap_or("");
            authority_kind(authority).ok_or("invalid web authority")?;
            return Ok(format!("{}://{rest}", scheme.to_ascii_lowercase()));
        }
    }
    if let Some((prefix, _)) = lower.split_once(':') {
        if matches!(
            prefix,
            "http"
                | "https"
                | "javascript"
                | "data"
                | "file"
                | "vbscript"
                | "blob"
                | "filesystem"
                | "about"
                | "chrome"
                | "nort"
                | "mailto"
                | "ftp"
                | "intent"
                | "view-source"
                | "devtools"
        ) {
            return Err("unsupported or incomplete navigation scheme");
        }
    }
    let authority = value.split(['/', '?', '#']).next().unwrap_or("");
    if !authority.chars().any(char::is_whitespace)
        && authority.contains('@')
        && authority.contains(':')
    {
        return Err("credential-bearing authority is not a search query");
    }
    let operator = lower.split_once(':').is_some_and(|(prefix, _)| {
        matches!(
            prefix,
            "site" | "intitle" | "inurl" | "filetype" | "before" | "after"
        )
    });
    if !operator && !value.contains('\\') {
        if let Some((local, explicit_host)) = authority_kind(authority) {
            if explicit_host {
                let address = if let Ok(ip @ IpAddr::V6(_)) = authority.parse::<IpAddr>() {
                    format!("[{ip}]{}", &value[authority.len()..])
                } else {
                    value.to_owned()
                };
                return Ok(format!(
                    "{}://{address}",
                    if local { "http" } else { "https" }
                ));
            }
        }
    }
    let provider = if google {
        "https://www.google.com/search?q="
    } else {
        "https://duckduckgo.com/?q="
    };
    // Worst case percent-encoding expands every byte to "%XX" (3x).
    let mut result = String::with_capacity(provider.len() + value.len() * 3);
    result.push_str(provider);
    for byte in value.bytes() {
        if byte.is_ascii_alphanumeric() || b"-._~".contains(&byte) {
            result.push(byte as char);
        } else {
            use std::fmt::Write;
            write!(&mut result, "%{byte:02X}").map_err(|_| "query encoding failed")?;
        }
    }
    Ok(result)
}

// (loopback, unambiguous host). Single words remain searches unless localhost,
// an IP literal, or an explicit port makes the user's navigation intent clear.
fn authority_kind(authority: &str) -> Option<(bool, bool)> {
    if authority.is_empty()
        || authority.contains(['@', '%', '\\'])
        || authority.chars().any(char::is_whitespace)
    {
        return None;
    }
    if let Ok(ip) = authority.parse::<IpAddr>() {
        return Some((ip.is_loopback(), true));
    }
    let (host, port) = if let Some(tail) = authority.strip_prefix('[') {
        let (ip, rest) = tail.split_once(']')?;
        let ip = ip.parse::<std::net::Ipv6Addr>().ok()?;
        if !valid_port(rest) {
            return None;
        }
        return Some((ip.is_loopback(), true));
    } else if let Some((host, port)) = authority.split_once(':') {
        (host, Some(port))
    } else {
        (authority, None)
    };
    if let Some(port) = port {
        if port.is_empty()
            || !port.bytes().all(|b| b.is_ascii_digit())
            || port.parse::<u16>().ok()? == 0
        {
            return None;
        }
    }
    let host = host.strip_suffix('.').unwrap_or(host);
    if let Ok(ip) = host.parse::<IpAddr>() {
        return Some((ip.is_loopback(), true));
    }
    if host.len() > 253
        || !host.split('.').all(|label| {
            !label.is_empty()
                && label.len() <= 63
                && !label.starts_with('-')
                && !label.ends_with('-')
                && label.chars().all(|c| c.is_alphanumeric() || c == '-')
        })
    {
        return None;
    }
    // Do not reinterpret malformed numeric IP literals as domain names.
    if host.contains('.') && host.bytes().all(|b| b.is_ascii_digit() || b == b'.') {
        return None;
    }
    let local =
        host.eq_ignore_ascii_case("localhost") || host.to_ascii_lowercase().ends_with(".localhost");
    Some((local, local || host.contains('.') || port.is_some()))
}

fn valid_port(tail: &str) -> bool {
    tail.is_empty()
        || tail.strip_prefix(':').is_some_and(|p| {
            !p.is_empty()
                && p.bytes().all(|b| b.is_ascii_digit())
                && p.parse::<u16>().is_ok_and(|p| p != 0)
        })
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn searches_words_phrases_and_operators_without_losing_characters() {
        for (input, encoded) in [
            ("youtube", "youtube"),
            ("chrome extensions", "chrome%20extensions"),
            ("ordenadores baratos", "ordenadores%20baratos"),
            ("C++ & Rust #1?", "C%2B%2B%20%26%20Rust%20%231%3F"),
            ("español", "espa%C3%B1ol"),
            ("site:example.com", "site%3Aexample.com"),
            ("why https://example.com", "why%20https%3A%2F%2Fexample.com"),
        ] {
            assert_eq!(
                resolve(input, true).unwrap(),
                format!("https://www.google.com/search?q={encoded}")
            );
            assert_eq!(
                resolve(input, false).unwrap(),
                format!("https://duckduckgo.com/?q={encoded}")
            );
        }
    }
    #[test]
    fn routes_domains_ips_localhost_and_explicit_urls() {
        for (input, expected) in [
            ("example.com/a?q=x#part", "https://example.com/a?q=x#part"),
            ("localhost:8080/a", "http://localhost:8080/a"),
            ("127.0.0.1:8000", "http://127.0.0.1:8000"),
            ("[::1]:8000/a", "http://[::1]:8000/a"),
            ("::1", "http://[::1]"),
            ("192.0.2.1", "https://192.0.2.1"),
            ("bücher.de", "https://bücher.de"),
            (" HTTPS://example.com/a b ", "https://example.com/a b"),
            ("nort://home", "https://nort.invalid/"),
            ("chrome://gpu", "chrome://gpu/"),
        ] {
            assert_eq!(resolve(input, true).unwrap(), expected);
        }
    }
    #[test]
    fn rejects_unsafe_or_malformed_explicit_navigation_without_searching_it() {
        for input in [
            "",
            " \t",
            "youtube\n",
            "https://example.com\0",
            "javascript:alert(1)",
            "data:text/html,test",
            "file:///private",
            "C:\\private.txt",
            "\\\\server\\share",
            "chrome://settings",
            "nort://extensions",
            "custom://execute",
            "https://",
            "https://user:password@example.com",
            "user:password@example.com",
            "https://exa mple.com",
            "https://%65xample.com",
            "https://example.com:99999",
            "https://[::1]:0",
            "https://999.1.1.1",
            "https://example.com\\@evil.com",
            "https://exam\u{202e}ple.com",
        ] {
            assert!(resolve(input, true).is_err(), "accepted {input:?}");
        }
        assert!(resolve(&"x".repeat(MAX_INPUT + 1), true).is_err());
    }
}
