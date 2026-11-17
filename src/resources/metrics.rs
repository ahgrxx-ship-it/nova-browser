#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct MemorySnapshot {
    /// Values are bytes. Metrics are kept separate to avoid misleading totals.
    pub working_set_bytes: u64,
    pub private_bytes: u64,
    pub gpu_memory_bytes: Option<u64>,
}

impl MemorySnapshot {
    pub fn new(
        working_set_bytes: u64,
        private_bytes: u64,
        gpu_memory_bytes: Option<u64>,
    ) -> Self {
        Self {
            working_set_bytes,
            private_bytes,
            gpu_memory_bytes,
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn keeps_metrics_separate() {
        let snapshot = MemorySnapshot::new(1_000, 600, Some(200));
        assert_eq!(snapshot.working_set_bytes, 1_000);
        assert_eq!(snapshot.private_bytes, 600);
        assert_eq!(snapshot.gpu_memory_bytes, Some(200));
    }

    #[test]
    fn allows_unknown_gpu_memory() {
        let snapshot = MemorySnapshot::new(1_000, 600, None);
        assert_eq!(snapshot.gpu_memory_bytes, None);
    }
}
