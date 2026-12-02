//! Keyboard shortcuts, popup policy and page output naming.

pub const MAX_FILENAME_CHARS: usize = 96;
pub const MAX_POPUP_LIMIT: u8 = 5;
pub const DEFAULT_POPUP_LIMIT: u8 = 1;

// ---------------------------------------------------------------------------
// Shortcuts
// ---------------------------------------------------------------------------

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum Key {
    Character(char),
    Tab,
    Escape,
    Enter,
    Delete,
    Function(u8),
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub struct Chord {
    pub ctrl: bool,
    pub shift: bool,
    pub alt: bool,
    pub key: Key,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Command {
    NewTab,
    CloseTab,
    ReopenClosedTab,
    DuplicateTab,
    PinTab,
    MuteTab,
    FindInPage,
    TabSearch,
    NextTab,
    PreviousTab,
    PrintPage,
    SavePage,
    ToggleSplitView,
    PictureInPicture,
    ToggleWorkspace,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum ShortcutError {
    ReservedChord,
    InvalidKey,
    MissingModifier,
    Conflict(Command),
}

impl Chord {
    pub fn new(ctrl: bool, shift: bool, alt: bool, key: Key) -> Result<Self, ShortcutError> {
        if !ctrl && !alt {
            return Err(ShortcutError::MissingModifier);
        }
        let key = match key {
            Key::Character(c) if c.is_ascii_alphabetic() => Key::Character(c.to_ascii_uppercase()),
            Key::Character(c) if c.is_ascii_digit() => Key::Character(c),
            Key::Character(_) => return Err(ShortcutError::InvalidKey),
            Key::Function(number) if (1..=24).contains(&number) => Key::Function(number),
            Key::Function(_) => return Err(ShortcutError::InvalidKey),
            other => other,
        };
        let chord = Self {
            ctrl,
            shift,
            alt,
            key,
        };
        if chord.is_reserved() {
            return Err(ShortcutError::ReservedChord);
        }
        Ok(chord)
    }

    fn is_reserved(&self) -> bool {
        (self.alt && self.key == Key::Function(4))
            || (self.ctrl && self.alt && self.key == Key::Delete)
    }
}

const DEFAULT_BINDINGS: [(Chord, Command); 13] = [
    (
        Chord {
            ctrl: true,
            shift: false,
            alt: false,
            key: Key::Character('T'),
        },
        Command::NewTab,
    ),
    (
        Chord {
            ctrl: true,
            shift: false,
            alt: false,
            key: Key::Character('W'),
        },
        Command::CloseTab,
    ),
    (
        Chord {
            ctrl: true,
            shift: true,
            alt: false,
            key: Key::Character('T'),
        },
        Command::ReopenClosedTab,
    ),
    (
        Chord {
            ctrl: true,
            shift: true,
            alt: false,
            key: Key::Character('D'),
        },
        Command::DuplicateTab,
    ),
    (
        Chord {
            ctrl: true,
            shift: true,
            alt: false,
            key: Key::Character('X'),
        },
        Command::PinTab,
    ),
    (
        Chord {
            ctrl: true,
            shift: true,
            alt: false,
            key: Key::Character('M'),
        },
        Command::MuteTab,
    ),
    (
        Chord {
            ctrl: true,
            shift: false,
            alt: false,
            key: Key::Character('F'),
        },
        Command::FindInPage,
    ),
    (
        Chord {
            ctrl: true,
            shift: true,
            alt: false,
            key: Key::Character('A'),
        },
        Command::TabSearch,
    ),
    (
        Chord {
            ctrl: true,
            shift: false,
            alt: false,
            key: Key::Tab,
        },
        Command::NextTab,
    ),
    (
        Chord {
            ctrl: true,
            shift: true,
            alt: false,
            key: Key::Tab,
        },
        Command::PreviousTab,
    ),
    (
        Chord {
            ctrl: true,
            shift: false,
            alt: false,
            key: Key::Character('P'),
        },
        Command::PrintPage,
    ),
    (
        Chord {
            ctrl: true,
            shift: false,
            alt: false,
            key: Key::Character('S'),
        },
        Command::SavePage,
    ),
    (
        Chord {
            ctrl: true,
            shift: true,
            alt: false,
            key: Key::Character('S'),
        },
        Command::ToggleSplitView,
    ),
];

#[derive(Debug, Default)]
pub struct ShortcutRegistry {
    bindings: Vec<(Chord, Command)>,
}

impl ShortcutRegistry {
    pub fn new() -> Self {
        Self::default()
    }

    pub fn with_defaults() -> Self {
        Self {
            bindings: DEFAULT_BINDINGS.to_vec(),
        }
    }

    pub fn bind(&mut self, chord: Chord, command: Command) -> Result<(), ShortcutError> {
        if let Some((_, existing)) = self
            .bindings
            .iter()
            .find(|(bound, existing)| *bound == chord && *existing != command)
        {
            return Err(ShortcutError::Conflict(*existing));
        }
        self.bindings
            .retain(|(bound, existing)| *existing != command || *bound == chord);
        if !self
            .bindings
            .iter()
            .any(|(bound, existing)| *bound == chord && *existing == command)
        {
            self.bindings.push((chord, command));
        }
        Ok(())
    }

    pub fn unbind(&mut self, chord: &Chord) -> Option<Command> {
        let index = self.bindings.iter().position(|(bound, _)| bound == chord)?;
        Some(self.bindings.remove(index).1)
    }

    pub fn resolve(&self, chord: &Chord) -> Option<Command> {
        self.bindings
            .iter()
            .find(|(bound, _)| bound == chord)
            .map(|(_, command)| *command)
    }

    pub fn chord_for(&self, command: Command) -> Option<Chord> {
        self.bindings
            .iter()
            .find(|(_, bound)| *bound == command)
            .map(|(chord, _)| *chord)
    }

    pub fn bindings(&self) -> &[(Chord, Command)] {
        &self.bindings
    }

    pub fn len(&self) -> usize {
        self.bindings.len()
    }

    pub fn is_empty(&self) -> bool {
        self.bindings.is_empty()
    }
}

// ---------------------------------------------------------------------------
// Popups
// ---------------------------------------------------------------------------

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct PopupRequest {
    pub url: String,
    pub user_gesture: bool,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum PopupBlockReason {
    InvalidUrl,
    UnsafeScheme,
    NoUserGesture,
    LimitReached,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum PopupDecision {
    Allow,
    Block(PopupBlockReason),
}

/// Per-navigation budget for `window.open`-style popups.
#[derive(Debug, Clone)]
pub struct PopupGuard {
    remaining: u8,
}

impl PopupGuard {
    pub fn new(limit: u8) -> Self {
        Self {
            remaining: limit.clamp(1, MAX_POPUP_LIMIT),
        }
    }

    pub fn remaining(&self) -> u8 {
        self.remaining
    }

    pub fn reset(&mut self, limit: u8) {
        self.remaining = limit.clamp(1, MAX_POPUP_LIMIT);
    }

    pub fn request(&mut self, request: &PopupRequest) -> PopupDecision {
        if !popup_url_is_valid(&request.url) {
            return PopupDecision::Block(PopupBlockReason::InvalidUrl);
        }
        if !popup_scheme_is_allowed(&request.url) {
            return PopupDecision::Block(PopupBlockReason::UnsafeScheme);
        }
        if !request.user_gesture {
            return PopupDecision::Block(PopupBlockReason::NoUserGesture);
        }
        if self.remaining == 0 {
            return PopupDecision::Block(PopupBlockReason::LimitReached);
        }
        self.remaining -= 1;
        PopupDecision::Allow
    }
}

impl Default for PopupGuard {
    fn default() -> Self {
        Self::new(DEFAULT_POPUP_LIMIT)
    }
}

fn popup_url_is_valid(url: &str) -> bool {
    let value = url.trim();
    !value.is_empty()
        && value.len() <= 2048
        && !value.chars().any(char::is_control)
        && value.chars().all(|c| !c.is_whitespace())
}

fn popup_scheme_is_allowed(url: &str) -> bool {
    let value = url.trim().to_ascii_lowercase();
    if value == "about:blank" {
        return true;
    }
    let Some((scheme, _)) = value.split_once(':') else {
        return false;
    };
    matches!(scheme, "http" | "https")
}

// ---------------------------------------------------------------------------
// Print and save
// ---------------------------------------------------------------------------

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum PageOutput {
    Print,
    SavePdf,
    SaveHtml,
    SaveMhtml,
}

impl PageOutput {
    pub fn extension(self) -> &'static str {
        match self {
            Self::Print => "",
            Self::SavePdf => "pdf",
            Self::SaveHtml => "html",
            Self::SaveMhtml => "mhtml",
        }
    }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct PageTarget {
    pub title: String,
    pub url: String,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct PrintSettings {
    pub scale_percent: u8,
    pub margins_mm: u8,
    pub background_graphics: bool,
    pub headers_and_footers: bool,
}

impl Default for PrintSettings {
    fn default() -> Self {
        Self {
            scale_percent: 100,
            margins_mm: 10,
            background_graphics: false,
            headers_and_footers: false,
        }
    }
}

impl PrintSettings {
    pub fn validate(&mut self) {
        self.scale_percent = self.scale_percent.clamp(10, 200);
        self.margins_mm = self.margins_mm.min(50);
    }
}

/// Builds a safe suggested filename (no directory components, no reserved
/// Windows devices, no control characters).
pub fn suggested_filename(target: &PageTarget, output: PageOutput) -> String {
    let mut base = sanitize_component(&target.title);
    if base.is_empty() {
        base = sanitize_component(&host_of(&target.url));
    }
    if base.is_empty() {
        base = "page".to_owned();
    }
    if is_reserved_windows_name(&base) {
        base = format!("nort-{base}");
    }
    match output.extension() {
        "" => base,
        extension => format!("{base}.{extension}"),
    }
}

pub fn sanitize_component(input: &str) -> String {
    let mut out = String::with_capacity(input.len());
    let mut last_dash = false;
    for c in input.chars() {
        if c.is_control() {
            continue;
        }
        let mapped = if c.is_whitespace()
            || matches!(c, '<' | '>' | ':' | '"' | '/' | '\\' | '|' | '?' | '*')
        {
            '-'
        } else {
            c
        };
        if mapped == '-' {
            if !last_dash && !out.is_empty() {
                out.push('-');
                last_dash = true;
            }
        } else {
            out.push(mapped);
            last_dash = false;
        }
    }
    let truncated: String = out.chars().take(MAX_FILENAME_CHARS).collect();
    truncated
        .trim_matches(|c: char| c == '-' || c == '.' || c == ' ')
        .to_owned()
}

fn host_of(url: &str) -> String {
    let without_scheme = url.split_once("://").map(|(_, rest)| rest).unwrap_or(url);
    without_scheme
        .split(['/', '?', '#'])
        .next()
        .unwrap_or("")
        .trim_start_matches("www.")
        .to_owned()
}

fn is_reserved_windows_name(name: &str) -> bool {
    let upper = name.to_ascii_uppercase();
    if matches!(upper.as_str(), "CON" | "PRN" | "AUX" | "NUL") {
        return true;
    }
    let bytes = upper.as_bytes();
    if bytes.len() == 4 && bytes[3].is_ascii_digit() {
        return matches!(&upper[..3], "COM" | "LPT");
    }
    false
}

#[cfg(test)]
mod tests {
    use super::*;

    fn chord(ctrl: bool, shift: bool, key: Key) -> Chord {
        Chord::new(ctrl, shift, false, key).unwrap()
    }

    fn target(title: &str, url: &str) -> PageTarget {
        PageTarget {
            title: title.to_owned(),
            url: url.to_owned(),
        }
    }

    #[test]
    fn default_shortcuts_cover_required_commands() {
        let registry = ShortcutRegistry::with_defaults();
        assert_eq!(registry.len(), 13);
        let find = chord(true, false, Key::Character('f'));
        assert_eq!(registry.resolve(&find), Some(Command::FindInPage));
        let reopen = chord(true, true, Key::Character('T'));
        assert_eq!(registry.resolve(&reopen), Some(Command::ReopenClosedTab));
        assert_eq!(registry.chord_for(Command::ReopenClosedTab), Some(reopen));
        let mut chords: Vec<Chord> = registry
            .bindings()
            .iter()
            .map(|(chord, _)| *chord)
            .collect();
        chords.sort_unstable_by_key(|chord| format!("{chord:?}"));
        chords.dedup();
        assert_eq!(chords.len(), registry.len());
    }

    #[test]
    fn rebinding_requires_explicit_conflict_resolution() {
        let mut registry = ShortcutRegistry::new();
        let ctrl_f = chord(true, false, Key::Character('F'));
        registry.bind(ctrl_f, Command::FindInPage).unwrap();
        assert_eq!(
            registry.bind(ctrl_f, Command::SavePage),
            Err(ShortcutError::Conflict(Command::FindInPage))
        );
        registry.unbind(&ctrl_f).unwrap();
        registry.bind(ctrl_f, Command::SavePage).unwrap();
        assert_eq!(registry.resolve(&ctrl_f), Some(Command::SavePage));

        let rebind = chord(true, true, Key::Character('F'));
        registry.bind(rebind, Command::SavePage).unwrap();
        assert_eq!(registry.chord_for(Command::SavePage), Some(rebind));
        assert_eq!(registry.len(), 1);
    }

    #[test]
    fn rejects_unusable_chords() {
        assert_eq!(
            Chord::new(false, true, false, Key::Character('F')),
            Err(ShortcutError::MissingModifier)
        );
        assert_eq!(
            Chord::new(true, false, false, Key::Character('ñ')),
            Err(ShortcutError::InvalidKey)
        );
        assert_eq!(
            Chord::new(true, false, false, Key::Function(30)),
            Err(ShortcutError::InvalidKey)
        );
        assert_eq!(
            Chord::new(false, false, true, Key::Function(4)),
            Err(ShortcutError::ReservedChord)
        );
        assert_eq!(
            Chord::new(true, false, true, Key::Delete),
            Err(ShortcutError::ReservedChord)
        );
    }

    #[test]
    fn popups_require_a_gesture() {
        let mut guard = PopupGuard::new(2);
        assert_eq!(
            guard.request(&PopupRequest {
                url: "https://example.com".to_owned(),
                user_gesture: false,
            }),
            PopupDecision::Block(PopupBlockReason::NoUserGesture)
        );
        assert_eq!(guard.remaining(), 2);
    }

    #[test]
    fn popups_respect_the_budget() {
        let mut guard = PopupGuard::new(2);
        let request = PopupRequest {
            url: "https://example.com/popup".to_owned(),
            user_gesture: true,
        };
        assert_eq!(guard.request(&request), PopupDecision::Allow);
        assert_eq!(guard.request(&request), PopupDecision::Allow);
        assert_eq!(
            guard.request(&request),
            PopupDecision::Block(PopupBlockReason::LimitReached)
        );
        guard.reset(1);
        assert_eq!(guard.request(&request), PopupDecision::Allow);
    }

    #[test]
    fn popups_block_unsafe_schemes() {
        let mut guard = PopupGuard::default();
        for url in [
            "javascript:alert(1)",
            "data:text/html,hi",
            "file:///C:/Windows/System32",
        ] {
            assert_eq!(
                guard.request(&PopupRequest {
                    url: url.to_owned(),
                    user_gesture: true,
                }),
                PopupDecision::Block(PopupBlockReason::UnsafeScheme),
                "accepted {url}"
            );
        }
        assert_eq!(
            guard.request(&PopupRequest {
                url: "about:blank".to_owned(),
                user_gesture: true,
            }),
            PopupDecision::Allow
        );
        assert_eq!(
            guard.request(&PopupRequest {
                url: "not a url".to_owned(),
                user_gesture: true,
            }),
            PopupDecision::Block(PopupBlockReason::InvalidUrl)
        );
    }

    #[test]
    fn builds_safe_filenames() {
        assert_eq!(
            suggested_filename(
                &target("Example Domain", "https://example.com"),
                PageOutput::SavePdf
            ),
            "Example-Domain.pdf"
        );
        assert_eq!(
            suggested_filename(
                &target("", "https://www.example.com/a"),
                PageOutput::SaveHtml
            ),
            "example.com.html"
        );
        assert_eq!(
            suggested_filename(&target("", ""), PageOutput::SaveMhtml),
            "page.mhtml"
        );
        let traversal = suggested_filename(
            &target("../../etc/passwd", "https://example.com"),
            PageOutput::SavePdf,
        );
        assert_eq!(traversal, "etc-passwd.pdf");
        assert!(!traversal.contains('/') && !traversal.contains('\\'));
        assert_eq!(
            suggested_filename(&target("CON", "https://example.com"), PageOutput::SaveHtml),
            "nort-CON.html"
        );
        assert_eq!(
            suggested_filename(
                &target("a\u{0}b:c*d", "https://example.com"),
                PageOutput::Print
            ),
            "ab-c-d"
        );
        assert_eq!(PageOutput::Print.extension(), "");
    }

    #[test]
    fn long_names_are_truncated() {
        let long = "a".repeat(MAX_FILENAME_CHARS + 50);
        let name = suggested_filename(&target(&long, ""), PageOutput::SavePdf);
        assert_eq!(name.len(), MAX_FILENAME_CHARS + ".pdf".len());
    }

    #[test]
    fn print_settings_are_clamped() {
        let mut settings = PrintSettings {
            scale_percent: 255,
            margins_mm: 90,
            background_graphics: true,
            headers_and_footers: false,
        };
        settings.validate();
        assert_eq!(settings.scale_percent, 200);
        assert_eq!(settings.margins_mm, 50);

        settings.scale_percent = 1;
        settings.validate();
        assert_eq!(settings.scale_percent, 10);
    }
}
