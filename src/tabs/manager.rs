use super::state::TabState;

#[derive(Debug, Default)]
pub struct TabManager {
    tabs: Vec<TabState>,
}

impl TabManager {
    pub fn insert(&mut self, tab: TabState) -> Result<(), &'static str> {
        if self.tabs.iter().any(|existing| existing.id == tab.id) {
            return Err("tab id already exists");
        }
        self.tabs.push(tab);
        Ok(())
    }

    pub fn tabs(&self) -> &[TabState] {
        &self.tabs
    }

    pub fn len(&self) -> usize {
        self.tabs.len()
    }

    pub fn is_empty(&self) -> bool {
        self.tabs.is_empty()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::tabs::state::TabActivity;

    fn tab(id: u64) -> TabState {
        TabState {
            id,
            activity: TabActivity::Background,
            has_unsaved_form_data: false,
            is_playing_audio: false,
            has_active_download: false,
        }
    }

    #[test]
    fn rejects_duplicate_ids() {
        let mut manager = TabManager::default();
        manager.insert(tab(7)).unwrap();
        assert!(manager.insert(tab(7)).is_err());
    }

    #[test]
    fn starts_empty() {
        let manager = TabManager::default();
        assert!(manager.is_empty());
        assert_eq!(manager.len(), 0);
        assert!(manager.tabs().is_empty());
    }

    #[test]
    fn preserves_insertion_order() {
        let mut manager = TabManager::default();
        manager.insert(tab(3)).unwrap();
        manager.insert(tab(1)).unwrap();
        manager.insert(tab(2)).unwrap();

        let ids: Vec<u64> = manager.tabs().iter().map(|tab| tab.id).collect();
        assert_eq!(ids, vec![3, 1, 2]);
        assert_eq!(manager.len(), 3);
    }
}
