#[derive(Debug, Clone, PartialEq, Eq)]
pub struct ProfileId(String);

impl ProfileId {
    pub fn new(value: impl Into<String>) -> Result<Self, &'static str> {
        let value = value.into();
        if value.is_empty() || value.len() > 64 {
            return Err("profile id must contain 1 to 64 bytes");
        }
        if !value
            .bytes()
            .all(|b| b.is_ascii_alphanumeric() || b == b'-' || b == b'_')
        {
            return Err("profile id may contain only ASCII letters, digits, '-' and '_'");
        }
        Ok(Self(value))
    }

    pub fn as_str(&self) -> &str {
        &self.0
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn accepts_safe_identifier() {
        let profile = ProfileId::new("work-profile_01").unwrap();
        assert_eq!(profile.as_str(), "work-profile_01");
    }

    #[test]
    fn accepts_sixty_four_bytes() {
        let value = "a".repeat(64);
        assert!(ProfileId::new(value).is_ok());
    }

    #[test]
    fn rejects_empty_and_oversized_ids() {
        assert!(ProfileId::new("").is_err());
        assert!(ProfileId::new("a".repeat(65)).is_err());
    }

    #[test]
    fn rejects_unsafe_characters() {
        for value in ["work profile", "work/profile", "work.profile", "perfil-ñ"] {
            assert!(ProfileId::new(value).is_err(), "accepted {value:?}");
        }
    }
}
