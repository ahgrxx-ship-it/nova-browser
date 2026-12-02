//! Search-engine selection and address-bar query resolution.

pub const MAX_ENGINES: usize = 32;
pub const MAX_NAME_BYTES: usize = 40;
pub const MAX_TEMPLATE_BYTES: usize = 2048;
pub const MAX_QUERY_BYTES: usize = 500;

pub const QUERY_PLACEHOLDER: &str = "{query}";

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct SearchEngine {
    pub id: String,
    pub name: String,
    pub template: String,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum SearchError {
    InvalidId,
    InvalidName,
    InvalidTemplate,
    EmptyQuery,
    QueryTooLong,
    ControlCharacters,
    UnknownEngine,
    DuplicateEngine,
    NoEngines,
    LastEngine,
    EngineLimit,
}

impl SearchEngine {
    pub fn new(id: &str, name: &str, template: &str) -> Result<Self, SearchError> {
        let id = id.trim();
        if id.is_empty()
            || id.len() > 32
            || !id
                .bytes()
                .all(|b| b.is_ascii_lowercase() || b.is_ascii_digit() || b == b'-')
        {
            return Err(SearchError::InvalidId);
        }
        let name = name.trim();
        if name.is_empty() || name.len() > MAX_NAME_BYTES || name.chars().any(char::is_control) {
            return Err(SearchError::InvalidName);
        }
        let template = template.trim();
        if template.len() > MAX_TEMPLATE_BYTES
            || template.chars().any(char::is_control)
            || !template.to_ascii_lowercase().starts_with("https://")
            || template.matches(QUERY_PLACEHOLDER).count() != 1
        {
            return Err(SearchError::InvalidTemplate);
        }
        Ok(Self {
            id: id.to_owned(),
            name: name.to_owned(),
            template: template.to_owned(),
        })
    }

    pub fn url_for(&self, query: &str) -> Result<String, SearchError> {
        let query = query.trim();
        if query.is_empty() {
            return Err(SearchError::EmptyQuery);
        }
        if query.chars().any(char::is_control) {
            return Err(SearchError::ControlCharacters);
        }
        if query.len() > MAX_QUERY_BYTES {
            return Err(SearchError::QueryTooLong);
        }
        Ok(self
            .template
            .replacen(QUERY_PLACEHOLDER, &encode_query(query), 1))
    }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct EngineSelection {
    engines: Vec<SearchEngine>,
    current: String,
}

impl EngineSelection {
    pub fn new(engines: Vec<SearchEngine>, default_id: &str) -> Result<Self, SearchError> {
        if engines.is_empty() {
            return Err(SearchError::NoEngines);
        }
        let mut unique: Vec<&str> = Vec::with_capacity(engines.len());
        for engine in &engines {
            if unique.contains(&engine.id.as_str()) {
                return Err(SearchError::DuplicateEngine);
            }
            unique.push(engine.id.as_str());
        }
        let current = if engines.iter().any(|engine| engine.id == default_id) {
            default_id.to_owned()
        } else {
            engines[0].id.clone()
        };
        Ok(Self { engines, current })
    }

    pub fn with_defaults() -> Self {
        Self::new(default_engines(), "duckduckgo").expect("built-in search engines are valid")
    }

    pub fn engines(&self) -> &[SearchEngine] {
        &self.engines
    }

    pub fn current(&self) -> &SearchEngine {
        self.engines
            .iter()
            .find(|engine| engine.id == self.current)
            .unwrap_or(&self.engines[0])
    }

    pub fn select(&mut self, id: &str) -> Result<(), SearchError> {
        if !self.engines.iter().any(|engine| engine.id == id) {
            return Err(SearchError::UnknownEngine);
        }
        self.current = id.to_owned();
        Ok(())
    }

    pub fn add(&mut self, engine: SearchEngine) -> Result<(), SearchError> {
        if self.engines.len() >= MAX_ENGINES {
            return Err(SearchError::EngineLimit);
        }
        if self.engines.iter().any(|existing| existing.id == engine.id) {
            return Err(SearchError::DuplicateEngine);
        }
        self.engines.push(engine);
        Ok(())
    }

    pub fn remove(&mut self, id: &str) -> Result<(), SearchError> {
        if self.engines.len() <= 1 {
            return Err(SearchError::LastEngine);
        }
        let index = self
            .engines
            .iter()
            .position(|engine| engine.id == id)
            .ok_or(SearchError::UnknownEngine)?;
        self.engines.remove(index);
        if self.current == id {
            self.current = self.engines[0].id.clone();
        }
        Ok(())
    }

    pub fn url_for(&self, query: &str) -> Result<String, SearchError> {
        self.current().url_for(query)
    }
}

pub fn default_engines() -> Vec<SearchEngine> {
    let definitions = [
        (
            "duckduckgo",
            "DuckDuckGo",
            "https://duckduckgo.com/?q={query}",
        ),
        (
            "google",
            "Google",
            "https://www.google.com/search?q={query}",
        ),
        ("bing", "Bing", "https://www.bing.com/search?q={query}"),
        (
            "brave",
            "Brave",
            "https://search.brave.com/search?q={query}",
        ),
        (
            "startpage",
            "Startpage",
            "https://www.startpage.com/sp/search?query={query}",
        ),
    ];
    definitions
        .iter()
        .map(|(id, name, template)| {
            SearchEngine::new(id, name, template).expect("built-in engine definition is valid")
        })
        .collect()
}

/// Resolves address-bar input to a URL, searching only when it is not a URL.
pub fn resolve_input(input: &str, engine: &SearchEngine) -> Result<String, SearchError> {
    let value = input.trim();
    if value.is_empty() {
        return Err(SearchError::EmptyQuery);
    }
    if value.chars().any(char::is_control) {
        return Err(SearchError::ControlCharacters);
    }
    if value.len() > MAX_QUERY_BYTES {
        return Err(SearchError::QueryTooLong);
    }
    if !looks_like_url(value) {
        return engine.url_for(value);
    }
    let lower = value.to_ascii_lowercase();
    if lower.contains("://") || lower.starts_with("about:") || lower.starts_with("nort:") {
        Ok(value.to_owned())
    } else {
        Ok(format!("https://{value}"))
    }
}

pub fn looks_like_url(input: &str) -> bool {
    let value = input.trim();
    if value.is_empty() || value.chars().any(char::is_control) {
        return false;
    }
    let lower = value.to_ascii_lowercase();
    if ["http://", "https://", "about:", "nort:", "file://"]
        .iter()
        .any(|prefix| lower.starts_with(prefix))
    {
        return true;
    }
    if !lower.contains(['.', ':']) {
        return false;
    }
    let host = lower
        .split(['/', '?', '#'])
        .next()
        .unwrap_or("")
        .split(':')
        .next()
        .unwrap_or("");
    if host.is_empty() {
        return false;
    }
    if host == "localhost" {
        return true;
    }
    if host.split('.').all(|part| part.parse::<u8>().is_ok()) && host.contains('.') {
        return true;
    }
    let Some(tld) = host.rsplit('.').next() else {
        return false;
    };
    host.contains('.') && tld.len() >= 2 && tld.chars().all(|c| c.is_ascii_alphabetic())
}

fn encode_query(query: &str) -> String {
    const HEX: &[u8; 16] = b"0123456789ABCDEF";
    let mut out = String::with_capacity(query.len());
    for byte in query.as_bytes() {
        match byte {
            b'A'..=b'Z' | b'a'..=b'z' | b'0'..=b'9' | b'-' | b'.' | b'_' | b'~' => {
                out.push(*byte as char);
            }
            other => {
                out.push('%');
                out.push(HEX[(other >> 4) as usize] as char);
                out.push(HEX[(other & 0x0F) as usize] as char);
            }
        }
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn built_in_engines_are_unique_and_https() {
        let engines = default_engines();
        assert_eq!(engines.len(), 5);
        for engine in &engines {
            assert!(engine.template.starts_with("https://"));
            assert!(engine.template.contains(QUERY_PLACEHOLDER));
        }
        let mut ids: Vec<&str> = engines.iter().map(|engine| engine.id.as_str()).collect();
        ids.sort_unstable();
        ids.dedup();
        assert_eq!(ids.len(), engines.len());
    }

    #[test]
    fn rejects_unsafe_templates() {
        assert_eq!(
            SearchEngine::new("x", "X", "http://example.com/?q={query}"),
            Err(SearchError::InvalidTemplate)
        );
        assert_eq!(
            SearchEngine::new("x", "X", "https://example.com/?q="),
            Err(SearchError::InvalidTemplate)
        );
        assert_eq!(
            SearchEngine::new("x", "X", "https://example.com/{query}?q={query}"),
            Err(SearchError::InvalidTemplate)
        );
        assert_eq!(
            SearchEngine::new("Bad Id", "X", "https://example.com/?q={query}"),
            Err(SearchError::InvalidId)
        );
        assert_eq!(
            SearchEngine::new("x", " ", "https://example.com/?q={query}"),
            Err(SearchError::InvalidName)
        );
    }

    #[test]
    fn percent_encodes_queries() {
        let engine = &default_engines()[0];
        assert_eq!(
            engine.url_for("café con leche").unwrap(),
            "https://duckduckgo.com/?q=caf%C3%A9%20con%20leche"
        );
        assert_eq!(
            engine.url_for("a&b=c").unwrap(),
            "https://duckduckgo.com/?q=a%26b%3Dc"
        );
    }

    #[test]
    fn query_validation() {
        let engine = &default_engines()[1];
        assert_eq!(engine.url_for("   "), Err(SearchError::EmptyQuery));
        assert_eq!(engine.url_for("a\nb"), Err(SearchError::ControlCharacters));
        let oversized = "a".repeat(MAX_QUERY_BYTES + 1);
        assert_eq!(engine.url_for(&oversized), Err(SearchError::QueryTooLong));
    }

    #[test]
    fn selection_falls_back_and_validates() {
        let mut selection = EngineSelection::new(default_engines(), "google").unwrap();
        assert_eq!(selection.current().id, "google");
        selection.select("brave").unwrap();
        assert_eq!(selection.current().id, "brave");
        assert_eq!(selection.select("nope"), Err(SearchError::UnknownEngine));

        let fallback = EngineSelection::new(default_engines(), "missing").unwrap();
        assert_eq!(fallback.current().id, "duckduckgo");
    }

    #[test]
    fn engine_list_can_be_edited_safely() {
        let mut selection = EngineSelection::with_defaults();
        let custom = SearchEngine::new(
            "wikipedia",
            "Wikipedia",
            "https://es.wikipedia.org/w/index.php?search={query}",
        )
        .unwrap();
        selection.add(custom).unwrap();
        assert_eq!(selection.engines().len(), 6);
        selection.select("wikipedia").unwrap();
        selection.remove("wikipedia").unwrap();
        assert_eq!(selection.current().id, "duckduckgo");

        let mut single = EngineSelection::new(
            vec![SearchEngine::new("only", "Only", "https://example.com/?q={query}").unwrap()],
            "only",
        )
        .unwrap();
        assert_eq!(single.remove("only"), Err(SearchError::LastEngine));
    }

    #[test]
    fn resolves_urls_and_searches() {
        let engine = &default_engines()[0];
        assert_eq!(
            resolve_input("example.com", engine).unwrap(),
            "https://example.com"
        );
        assert_eq!(
            resolve_input("https://example.com/a?b=1", engine).unwrap(),
            "https://example.com/a?b=1"
        );
        assert_eq!(
            resolve_input("rust language", engine).unwrap(),
            "https://duckduckgo.com/?q=rust%20language"
        );
        assert_eq!(resolve_input("about:blank", engine).unwrap(), "about:blank");
        assert_eq!(
            resolve_input("http://localhost:8080", engine).unwrap(),
            "http://localhost:8080"
        );
        assert_eq!(resolve_input("  ", engine), Err(SearchError::EmptyQuery));
    }

    #[test]
    fn url_detection_rejects_plain_words() {
        assert!(!looks_like_url("hello"));
        assert!(!looks_like_url("nort browser"));
        assert!(looks_like_url("nort.app"));
        assert!(looks_like_url("localhost:3000"));
        assert!(looks_like_url("127.0.0.1"));
    }
}
