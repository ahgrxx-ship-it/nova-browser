//! Find-in-page state. The engine reports match counts; this module owns the
//! query policy, wrap-around navigation and match counting for local documents.

pub const MAX_QUERY_BYTES: usize = 200;
pub const MAX_MATCHES: usize = 10_000;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FindOptions {
    pub case_sensitive: bool,
    pub whole_word: bool,
}

impl Default for FindOptions {
    fn default() -> Self {
        Self {
            case_sensitive: false,
            whole_word: false,
        }
    }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum FindError {
    EmptyQuery,
    ControlCharacters,
    QueryTooLong,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct FindState {
    query: String,
    options: FindOptions,
    matches: usize,
    current: Option<usize>,
}

impl FindState {
    pub fn new(options: FindOptions) -> Self {
        Self {
            query: String::new(),
            options,
            matches: 0,
            current: None,
        }
    }

    pub fn options(&self) -> FindOptions {
        self.options
    }

    pub fn query(&self) -> &str {
        &self.query
    }

    pub fn matches(&self) -> usize {
        self.matches
    }

    /// 0-based index of the selected match within the document.
    pub fn current(&self) -> Option<usize> {
        self.current
    }

    /// 1-based position for UI display.
    pub fn position(&self) -> Option<usize> {
        self.current.map(|index| index + 1)
    }

    pub fn set_query(&mut self, query: &str, document: &str) -> Result<(), FindError> {
        if query.chars().any(char::is_control) {
            return Err(FindError::ControlCharacters);
        }
        let query = query.trim();
        if query.len() > MAX_QUERY_BYTES {
            return Err(FindError::QueryTooLong);
        }
        self.query.clear();
        if !query.is_empty() {
            self.query.push_str(query);
        }
        self.refresh(document);
        Ok(())
    }

    pub fn set_options(&mut self, options: FindOptions, document: &str) {
        self.options = options;
        self.refresh(document);
    }

    pub fn refresh(&mut self, document: &str) {
        self.matches = count_matches(document, &self.query, self.options);
        self.current = if self.matches == 0 { None } else { Some(0) };
    }

    pub fn next(&mut self) -> Option<usize> {
        if self.matches == 0 {
            return None;
        }
        let next = match self.current {
            Some(index) => (index + 1) % self.matches,
            None => 0,
        };
        self.current = Some(next);
        self.current
    }

    pub fn previous(&mut self) -> Option<usize> {
        if self.matches == 0 {
            return None;
        }
        let previous = match self.current {
            Some(0) | None => self.matches - 1,
            Some(index) => index - 1,
        };
        self.current = Some(previous);
        self.current
    }

    pub fn clear(&mut self) {
        self.query.clear();
        self.matches = 0;
        self.current = None;
    }
}

pub fn count_matches(document: &str, query: &str, options: FindOptions) -> usize {
    if query.is_empty() {
        return 0;
    }
    let (haystack, needle) = if options.case_sensitive {
        (document.to_owned(), query.to_owned())
    } else {
        (document.to_lowercase(), query.to_lowercase())
    };
    if needle.is_empty() {
        return 0;
    }
    let mut count = 0;
    for (start, _) in haystack.match_indices(&needle) {
        if count >= MAX_MATCHES {
            break;
        }
        let end = start + needle.len();
        if options.whole_word && !is_whole_word(&haystack, start, end) {
            continue;
        }
        count += 1;
    }
    count
}

fn is_whole_word(text: &str, start: usize, end: usize) -> bool {
    let before = text[..start].chars().next_back();
    let after = text[end..].chars().next();
    !before.map(is_word_char).unwrap_or(false) && !after.map(is_word_char).unwrap_or(false)
}

fn is_word_char(c: char) -> bool {
    c.is_alphanumeric() || c == '_'
}

#[cfg(test)]
mod tests {
    use super::*;

    const DOCUMENT: &str = "Nort finds fast. Fast tabs, fast pages. FAST!";

    #[test]
    fn counts_case_insensitively_by_default() {
        let mut find = FindState::new(FindOptions::default());
        find.set_query("fast", DOCUMENT).unwrap();
        assert_eq!(find.matches(), 4);
        assert_eq!(find.position(), Some(1));
    }

    #[test]
    fn honours_case_sensitivity() {
        let options = FindOptions {
            case_sensitive: true,
            whole_word: false,
        };
        let mut find = FindState::new(options);
        find.set_query("FAST", DOCUMENT).unwrap();
        assert_eq!(find.matches(), 1);
    }

    #[test]
    fn honours_whole_word() {
        let options = FindOptions {
            case_sensitive: false,
            whole_word: true,
        };
        let mut find = FindState::new(options);
        find.set_query("fast", "fast faster fast").unwrap();
        assert_eq!(find.matches(), 2);
    }

    #[test]
    fn navigation_wraps_around() {
        let mut find = FindState::new(FindOptions::default());
        find.set_query("fast", DOCUMENT).unwrap();
        assert_eq!(find.next(), Some(1));
        assert_eq!(find.next(), Some(2));
        assert_eq!(find.next(), Some(3));
        assert_eq!(find.next(), Some(0));
        assert_eq!(find.previous(), Some(3));
    }

    #[test]
    fn empty_query_clears_results() {
        let mut find = FindState::new(FindOptions::default());
        find.set_query("fast", DOCUMENT).unwrap();
        find.set_query("   ", DOCUMENT).unwrap();
        assert_eq!(find.matches(), 0);
        assert_eq!(find.current(), None);
        assert_eq!(find.next(), None);
    }

    #[test]
    fn rejects_control_characters_and_oversized_queries() {
        let mut find = FindState::new(FindOptions::default());
        assert_eq!(
            find.set_query("fast\n", DOCUMENT),
            Err(FindError::ControlCharacters)
        );
        let oversized = "a".repeat(MAX_QUERY_BYTES + 1);
        assert_eq!(
            find.set_query(&oversized, DOCUMENT),
            Err(FindError::QueryTooLong)
        );
    }

    #[test]
    fn refresh_recounts_after_document_change() {
        let mut find = FindState::new(FindOptions::default());
        find.set_query("fast", "fast").unwrap();
        assert_eq!(find.matches(), 1);
        find.refresh("fast fast fast");
        assert_eq!(find.matches(), 3);
    }
}
