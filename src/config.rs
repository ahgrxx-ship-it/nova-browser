use serde::{Deserialize, Serialize};

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
pub struct NovaConfig {
    pub resource_mode: ResourceMode,
    pub progressive_restore: bool,
}

impl Default for NovaConfig {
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
        let config = NovaConfig::default();
        assert_eq!(config.resource_mode, ResourceMode::Balanced);
        assert!(config.progressive_restore);
    }
}
