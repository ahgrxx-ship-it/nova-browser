use serde::{Deserialize, Serialize};

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
pub struct NortConfig {
    pub resource_mode: ResourceMode,
    pub progressive_restore: bool,
}

/// Historical name retained for existing callers.
pub use NortConfig as NovaConfig;

impl Default for NortConfig {
    fn default() -> Self {
        Self {
            resource_mode: ResourceMode::Balanced,
            progressive_restore: true,
        }
    }
}

#[derive(Debug, Clone, Copy, Serialize, Deserialize, PartialEq, Eq)]
#[serde(rename_all = "snake_case")]
pub enum ResourceMode {
    Feather,
    Balanced,
    Performance,
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn defaults_are_conservative() {
        let config = NortConfig::default();
        assert_eq!(config.resource_mode, ResourceMode::Balanced);
        assert!(config.progressive_restore);
    }
}
