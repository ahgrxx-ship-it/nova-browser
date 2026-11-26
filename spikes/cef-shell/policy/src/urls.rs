//! Local persistence policy. Retain semantic query/fragment data; omit links
//! containing recognized authentication material rather than saving broken URLs.
pub fn persistable(input: &str) -> bool {
    if input.len() > 8192
        || input.chars().any(|c| c.is_control() || c.is_whitespace())
        || input.contains(['\\', '<', '>', '"'])
    {
        return false;
    }
    let Some((scheme, rest)) = input.split_once("://") else {
        return false;
    };
    if !matches!(scheme, "https" | "http") {
        return false;
    }
    let authority = rest.split(['/', '?', '#']).next().unwrap_or("");
    if authority.is_empty() || authority.contains(['@', '%']) {
        return false;
    }
    let (host, port) = if let Some(ip) = authority.strip_prefix('[') {
        let Some((ip, tail)) = ip.split_once(']') else {
            return false;
        };
        if ip.parse::<std::net::Ipv6Addr>().is_err() {
            return false;
        }
        (ip, tail)
    } else {
        let end = authority.find(':').unwrap_or(authority.len());
        let host = &authority[..end];
        if host.len() > 253
            || !host.trim_end_matches('.').split('.').all(|label| {
                !label.is_empty()
                    && label.len() <= 63
                    && !label.starts_with('-')
                    && !label.ends_with('-')
                    && label
                        .bytes()
                        .all(|b| b.is_ascii_alphanumeric() || b == b'-')
            })
        {
            return false;
        }
        (host, &authority[end..])
    };
    if host
        .trim_end_matches('.')
        .eq_ignore_ascii_case("nort.invalid")
        || !(port.is_empty()
            || port.strip_prefix(':').is_some_and(|p| {
                !p.is_empty() && p.bytes().all(|b| b.is_ascii_digit()) && p.parse::<u16>().is_ok()
            }))
    {
        return false;
    }
    let tail = &rest[authority.len()..];
    // A fragment may be a hash route with its own query. Inspect key/value
    // boundaries without re-encoding values or losing navigational semantics.
    for component in tail.split(['?', '#']).skip(1) {
        for pair in component.split(['&', ';']) {
            let Some((raw, _)) = pair.split_once('=') else {
                continue;
            };
            let Some(key) = key(raw) else {
                return false;
            };
            if matches!(
                key.as_str(),
                "token"
                    | "accesstoken"
                    | "idtoken"
                    | "refreshtoken"
                    | "auth"
                    | "authorization"
                    | "password"
                    | "passwd"
                    | "pwd"
                    | "clientsecret"
                    | "apikey"
                    | "key"
                    | "accesskey"
                    | "code"
                    | "state"
                    | "session"
                    | "sessionid"
                    | "jwt"
                    | "bearer"
                    | "sig"
                    | "signature"
                    | "xgoogcredential"
                    | "xgoogsignature"
            ) || key.starts_with("xamz")
            {
                return false;
            }
        }
    }
    true
}
fn key(input: &str) -> Option<String> {
    let mut bytes = input.bytes();
    let mut key = String::new();
    while let Some(b) = bytes.next() {
        let b = if b == b'%' {
            let a = (bytes.next()? as char).to_digit(16)?;
            let b = (bytes.next()? as char).to_digit(16)?;
            (a * 16 + b) as u8
        } else {
            b
        };
        if b.is_ascii_control() || b == b'%' {
            return None;
        }
        if !matches!(b, b'_' | b'-' | b'+' | b' ') {
            key.push((b as char).to_ascii_lowercase());
        }
    }
    Some(key)
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn preserves_semantic_addresses_exactly() {
        for url in [
            "https://www.youtube.com/watch?v=aqz-KE-bpKQ&t=10#chapter",
            "https://docs.google.com/document/d/example/edit?tab=t.1#heading=h.abc",
            "https://example.org/?q=Rust%20browser&page=2#/document/12?view=edit",
            "https://[::1]:8443/path?a=b#section",
        ] {
            assert!(persistable(url), "{url}");
        }
    }
    #[test]
    fn omits_known_credentials_and_encoded_keys() {
        for tail in [
            "?access_token=private",
            "#access%5Ftoken=private",
            "?Password=p",
            "?client-secret=p",
            "?code=oauth-code&state=nonce",
            "?X-Amz-Signature=s",
            "#route?token=secret",
            "?%00token=x",
            "?%25token=x",
        ] {
            assert!(!persistable(&format!("https://example.com/{tail}")));
        }
        for url in [
            "file:///x",
            "https://a:b@example.com/",
            "https://nort.invalid.?x=y",
            "https://%6eort.invalid/",
            "https://example.com:abc/",
            "https://[bad]/",
        ] {
            assert!(!persistable(url));
        }
    }
}
