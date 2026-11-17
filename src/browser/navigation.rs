#[derive(Debug, Clone, PartialEq, Eq)]
pub struct NavigationTarget(String);

impl NavigationTarget {
    pub fn parse(input: &str) -> Result<Self, &'static str> {
        if input.chars().any(char::is_control) {
            return Err("navigation target contains control characters");
        }
        let value = input.trim();
        if value.is_empty() {
            return Err("navigation target cannot be empty");
        }
        Ok(Self(value.to_owned()))
    }

    pub fn as_str(&self) -> &str {
        &self.0
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn rejects_empty_target() {
        assert!(NavigationTarget::parse("  ").is_err());
    }

    #[test]
    fn preserves_non_empty_target() {
        let target = NavigationTarget::parse("https://example.com").unwrap();
        assert_eq!(target.as_str(), "https://example.com");
    }

    #[test]
    fn trims_surrounding_whitespace() {
        let target = NavigationTarget::parse("  https://example.com  ").unwrap();
        assert_eq!(target.as_str(), "https://example.com");
    }

    #[test]
    fn rejects_control_characters() {
        for value in ["https://example.com\n", "https://example.com\tpath", "a\0b"] {
            assert!(
                NavigationTarget::parse(value).is_err(),
                "accepted {value:?}"
            );
        }
    }
}
