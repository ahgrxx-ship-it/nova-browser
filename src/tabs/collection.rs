use super::state::{TabActivity, TabState};

pub const MAX_TABS: usize = 500;
pub const MAX_CLOSED_HISTORY: usize = 25;
pub const MAX_TITLE_BYTES: usize = 512;
pub const MAX_URL_BYTES: usize = 2048;
pub const MAX_GROUP_NAME_BYTES: usize = 40;
pub const MAX_SEARCH_RESULTS: usize = 50;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum MediaIndicator {
    None,
    Playing,
    Muted,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub struct GroupId(pub u64);

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum GroupColor {
    Grey,
    Blue,
    Red,
    Yellow,
    Green,
    Pink,
    Purple,
    Cyan,
    Orange,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct TabGroup {
    pub id: GroupId,
    pub name: String,
    pub color: GroupColor,
    pub collapsed: bool,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Tab {
    pub id: u64,
    pub title: String,
    pub url: String,
    pub pinned: bool,
    pub audible: bool,
    pub muted: bool,
    pub group: Option<GroupId>,
    pub state: TabState,
}

impl Tab {
    pub fn indicator(&self) -> MediaIndicator {
        if self.muted {
            MediaIndicator::Muted
        } else if self.audible {
            MediaIndicator::Playing
        } else {
            MediaIndicator::None
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum TabError {
    TabLimitReached,
    DuplicateTabId,
    UnknownTab,
    UnknownGroup,
    InvalidTitle,
    InvalidUrl,
    InvalidGroupName,
    GroupNameInUse,
}

#[derive(Debug, Clone)]
struct ClosedTab {
    tab: Tab,
    index: usize,
    group: Option<TabGroup>,
}

/// Per-workspace-independent tab strip model.
///
/// Invariant: pinned tabs form a contiguous block at the front of the strip.
/// No engine, renderer, or OS process is involved; this is pure state.
#[derive(Debug, Default)]
pub struct TabCollection {
    tabs: Vec<Tab>,
    groups: Vec<TabGroup>,
    closed: Vec<ClosedTab>,
    active: Option<u64>,
    next_group_id: u64,
}

impl TabCollection {
    pub fn new() -> Self {
        Self::default()
    }

    pub fn open(&mut self, id: u64, title: &str, url: &str) -> Result<u64, TabError> {
        if self.tabs.len() >= MAX_TABS {
            return Err(TabError::TabLimitReached);
        }
        if self.tabs.iter().any(|tab| tab.id == id) {
            return Err(TabError::DuplicateTabId);
        }
        let tab = build_tab(id, title, url)?;
        self.tabs.push(tab);
        if self.active.is_none() {
            self.apply_active(Some(id));
        }
        Ok(id)
    }

    pub fn tabs(&self) -> &[Tab] {
        &self.tabs
    }

    pub fn len(&self) -> usize {
        self.tabs.len()
    }

    pub fn is_empty(&self) -> bool {
        self.tabs.is_empty()
    }

    pub fn tab(&self, id: u64) -> Option<&Tab> {
        self.tabs.iter().find(|tab| tab.id == id)
    }

    pub fn active(&self) -> Option<u64> {
        self.active
    }

    pub fn active_tab(&self) -> Option<&Tab> {
        self.active.and_then(|id| self.tab(id))
    }

    pub fn activate(&mut self, id: u64) -> Result<(), TabError> {
        if self.tab(id).is_none() {
            return Err(TabError::UnknownTab);
        }
        self.apply_active(Some(id));
        Ok(())
    }

    /// Updates the displayed URL, for example after a redirect.
    pub fn set_location(&mut self, id: u64, url: &str) -> Result<(), TabError> {
        let value = validate_url(url)?;
        let tab = self.tab_mut(id)?;
        tab.url = value;
        Ok(())
    }

    pub fn set_title(&mut self, id: u64, title: &str) -> Result<(), TabError> {
        let value = validate_title(title)?;
        let tab = self.tab_mut(id)?;
        tab.title = value;
        Ok(())
    }

    pub fn set_pinned(&mut self, id: u64, pinned: bool) -> Result<(), TabError> {
        let index = self.index_of(id)?;
        let mut tab = self.tabs.remove(index);
        tab.pinned = pinned;
        let insert_at = if pinned {
            self.tabs.iter().take_while(|other| other.pinned).count()
        } else {
            self.tabs
                .iter()
                .position(|other| !other.pinned)
                .unwrap_or(self.tabs.len())
        };
        self.tabs.insert(insert_at, tab);
        Ok(())
    }

    pub fn duplicate(&mut self, id: u64, new_id: u64) -> Result<u64, TabError> {
        if self.tabs.len() >= MAX_TABS {
            return Err(TabError::TabLimitReached);
        }
        if self.tabs.iter().any(|tab| tab.id == new_id) {
            return Err(TabError::DuplicateTabId);
        }
        let index = self.index_of(id)?;
        let mut copy = self.tabs[index].clone();
        copy.id = new_id;
        copy.state.id = new_id;
        copy.state.activity = TabActivity::Background;
        copy.state.has_unsaved_form_data = false;
        copy.state.has_active_download = false;
        copy.state.is_playing_audio = false;
        copy.audible = false;
        self.tabs.insert(index + 1, copy);
        Ok(new_id)
    }

    pub fn close(&mut self, id: u64) -> Result<Tab, TabError> {
        let index = self.index_of(id)?;
        let group_snapshot = self.tabs[index]
            .group
            .and_then(|gid| self.groups.iter().find(|group| group.id == gid).cloned());
        let tab = self.tabs.remove(index);
        if let Some(gid) = tab.group {
            if !self.tabs.iter().any(|other| other.group == Some(gid)) {
                self.groups.retain(|group| group.id != gid);
            }
        }
        if self.closed.len() >= MAX_CLOSED_HISTORY {
            self.closed.remove(0);
        }
        self.closed.push(ClosedTab {
            tab: tab.clone(),
            index,
            group: group_snapshot,
        });
        if self.active == Some(id) {
            let next = if self.tabs.is_empty() {
                None
            } else if index < self.tabs.len() {
                Some(self.tabs[index].id)
            } else {
                Some(self.tabs[index - 1].id)
            };
            self.apply_active(next);
        }
        Ok(tab)
    }

    pub fn closed_count(&self) -> usize {
        self.closed.len()
    }

    /// Restores the most recently closed tab, including its position and group.
    pub fn reopen_last(&mut self) -> Option<u64> {
        let entry = self.closed.pop()?;
        let ClosedTab {
            mut tab,
            index,
            group,
        } = entry;
        if self.tabs.len() >= MAX_TABS || self.tabs.iter().any(|other| other.id == tab.id) {
            return None;
        }
        if let Some(gid) = tab.group {
            if !self.groups.iter().any(|existing| existing.id == gid) {
                match group {
                    Some(group) => self.groups.push(group),
                    None => tab.group = None,
                }
            }
        }
        let id = tab.id;
        let pinned_count = self.tabs.iter().take_while(|other| other.pinned).count();
        let position = if tab.pinned {
            index.min(pinned_count)
        } else {
            index.max(pinned_count).min(self.tabs.len())
        };
        self.tabs.insert(position, tab);
        self.apply_active(Some(id));
        Some(id)
    }

    pub fn move_to(&mut self, id: u64, target: usize) -> Result<(), TabError> {
        let from = self.index_of(id)?;
        let tab = self.tabs.remove(from);
        let pinned_count = self.tabs.iter().take_while(|other| other.pinned).count();
        let target = if tab.pinned {
            target.min(pinned_count)
        } else {
            target.max(pinned_count)
        };
        let target = target.min(self.tabs.len());
        self.tabs.insert(target, tab);
        Ok(())
    }

    /// Case-insensitive match over title, URL and group name, pinned-first.
    pub fn search(&self, query: &str) -> Vec<u64> {
        let needle = query.trim().to_lowercase();
        if needle.is_empty() {
            return Vec::new();
        }
        self.tabs
            .iter()
            .filter(|tab| {
                let group_matches = tab
                    .group
                    .and_then(|gid| self.groups.iter().find(|group| group.id == gid))
                    .map(|group| group.name.to_lowercase().contains(&needle))
                    .unwrap_or(false);
                tab.title.to_lowercase().contains(&needle)
                    || tab.url.to_lowercase().contains(&needle)
                    || group_matches
            })
            .map(|tab| tab.id)
            .take(MAX_SEARCH_RESULTS)
            .collect()
    }

    pub fn set_muted(&mut self, id: u64, muted: bool) -> Result<(), TabError> {
        let tab = self.tab_mut(id)?;
        tab.muted = muted;
        Ok(())
    }

    pub fn toggle_mute(&mut self, id: u64) -> Result<bool, TabError> {
        let tab = self.tab_mut(id)?;
        tab.muted = !tab.muted;
        Ok(tab.muted)
    }

    pub fn set_audible(&mut self, id: u64, audible: bool) -> Result<(), TabError> {
        let tab = self.tab_mut(id)?;
        tab.audible = audible;
        tab.state.is_playing_audio = audible;
        Ok(())
    }

    pub fn audible_count(&self) -> usize {
        self.tabs
            .iter()
            .filter(|tab| tab.audible && !tab.muted)
            .count()
    }

    pub fn muted_count(&self) -> usize {
        self.tabs.iter().filter(|tab| tab.muted).count()
    }

    pub fn groups(&self) -> &[TabGroup] {
        &self.groups
    }

    pub fn group_of(&self, id: u64) -> Option<GroupId> {
        self.tab(id).and_then(|tab| tab.group)
    }

    pub fn create_group(&mut self, name: &str, color: GroupColor) -> Result<GroupId, TabError> {
        let name = validate_group_name(name)?;
        if self
            .groups
            .iter()
            .any(|group| group.name.eq_ignore_ascii_case(&name))
        {
            return Err(TabError::GroupNameInUse);
        }
        self.next_group_id += 1;
        let id = GroupId(self.next_group_id);
        self.groups.push(TabGroup {
            id,
            name,
            color,
            collapsed: false,
        });
        Ok(id)
    }

    pub fn add_to_group(&mut self, id: u64, group: GroupId) -> Result<(), TabError> {
        if !self.groups.iter().any(|existing| existing.id == group) {
            return Err(TabError::UnknownGroup);
        }
        self.tab_mut(id)?.group = Some(group);
        Ok(())
    }

    pub fn remove_from_group(&mut self, id: u64) -> Result<(), TabError> {
        let group = self.tab_mut(id)?.group;
        self.tab_mut(id)?.group = None;
        if let Some(gid) = group {
            self.prune_group(gid);
        }
        Ok(())
    }

    pub fn rename_group(&mut self, group: GroupId, name: &str) -> Result<(), TabError> {
        let name = validate_group_name(name)?;
        if self
            .groups
            .iter()
            .any(|existing| existing.id != group && existing.name.eq_ignore_ascii_case(&name))
        {
            return Err(TabError::GroupNameInUse);
        }
        let target = self
            .groups
            .iter_mut()
            .find(|existing| existing.id == group)
            .ok_or(TabError::UnknownGroup)?;
        target.name = name;
        Ok(())
    }

    pub fn set_group_collapsed(&mut self, group: GroupId, collapsed: bool) -> Result<(), TabError> {
        let target = self
            .groups
            .iter_mut()
            .find(|existing| existing.id == group)
            .ok_or(TabError::UnknownGroup)?;
        target.collapsed = collapsed;
        Ok(())
    }

    pub fn delete_group(&mut self, group: GroupId) -> Result<(), TabError> {
        if !self.groups.iter().any(|existing| existing.id == group) {
            return Err(TabError::UnknownGroup);
        }
        for tab in &mut self.tabs {
            if tab.group == Some(group) {
                tab.group = None;
            }
        }
        self.groups.retain(|existing| existing.id != group);
        Ok(())
    }

    fn prune_group(&mut self, group: GroupId) {
        if !self.tabs.iter().any(|tab| tab.group == Some(group)) {
            self.groups.retain(|existing| existing.id != group);
        }
    }

    fn tab_mut(&mut self, id: u64) -> Result<&mut Tab, TabError> {
        self.tabs
            .iter_mut()
            .find(|tab| tab.id == id)
            .ok_or(TabError::UnknownTab)
    }

    fn index_of(&self, id: u64) -> Result<usize, TabError> {
        self.tabs
            .iter()
            .position(|tab| tab.id == id)
            .ok_or(TabError::UnknownTab)
    }

    fn apply_active(&mut self, id: Option<u64>) {
        let previous = self.active;
        if let Some(previous_id) = previous {
            if Some(previous_id) != id {
                if let Some(tab) = self.tabs.iter_mut().find(|tab| tab.id == previous_id) {
                    if tab.state.activity == TabActivity::Active {
                        tab.state.activity = TabActivity::Recent;
                    }
                }
            }
        }
        self.active = id;
        if let Some(next_id) = id {
            if let Some(tab) = self.tabs.iter_mut().find(|tab| tab.id == next_id) {
                tab.state.activity = TabActivity::Active;
            }
        }
    }
}

fn build_tab(id: u64, title: &str, url: &str) -> Result<Tab, TabError> {
    let title = validate_title(title)?;
    let url = validate_url(url)?;
    Ok(Tab {
        id,
        title,
        url,
        pinned: false,
        audible: false,
        muted: false,
        group: None,
        state: TabState {
            id,
            activity: TabActivity::Background,
            has_unsaved_form_data: false,
            is_playing_audio: false,
            has_active_download: false,
        },
    })
}

fn validate_title(title: &str) -> Result<String, TabError> {
    if title.chars().any(char::is_control) {
        return Err(TabError::InvalidTitle);
    }
    let title = title.trim();
    if title.len() > MAX_TITLE_BYTES {
        return Err(TabError::InvalidTitle);
    }
    Ok(title.to_owned())
}

fn validate_url(url: &str) -> Result<String, TabError> {
    if url.chars().any(char::is_control) {
        return Err(TabError::InvalidUrl);
    }
    let url = url.trim();
    if url.is_empty() || url.len() > MAX_URL_BYTES {
        return Err(TabError::InvalidUrl);
    }
    Ok(url.to_owned())
}

fn validate_group_name(name: &str) -> Result<String, TabError> {
    let name = name.trim();
    if name.is_empty() || name.len() > MAX_GROUP_NAME_BYTES || name.chars().any(char::is_control) {
        return Err(TabError::InvalidGroupName);
    }
    Ok(name.to_owned())
}

#[cfg(test)]
mod tests {
    use super::*;

    fn strip() -> TabCollection {
        TabCollection::new()
    }

    fn open_three() -> TabCollection {
        let mut tabs = strip();
        tabs.open(1, "Example", "https://example.com").unwrap();
        tabs.open(2, "Docs", "https://docs.example.com").unwrap();
        tabs.open(3, "News", "https://news.example.com").unwrap();
        tabs
    }

    fn ids(tabs: &TabCollection) -> Vec<u64> {
        tabs.tabs().iter().map(|tab| tab.id).collect()
    }

    #[test]
    fn first_tab_becomes_active() {
        let mut tabs = strip();
        tabs.open(1, "Example", "https://example.com").unwrap();
        assert_eq!(tabs.active(), Some(1));
        tabs.open(2, "Docs", "https://docs.example.com").unwrap();
        assert_eq!(tabs.active(), Some(1));
    }

    #[test]
    fn activation_moves_previous_tab_to_recent() {
        let mut tabs = open_three();
        tabs.activate(2).unwrap();
        assert_eq!(tabs.active(), Some(2));
        assert_eq!(tabs.tab(1).unwrap().state.activity, TabActivity::Recent);
        assert_eq!(tabs.tab(2).unwrap().state.activity, TabActivity::Active);
    }

    #[test]
    fn pinned_tabs_form_a_contiguous_block() {
        let mut tabs = open_three();
        tabs.set_pinned(3, true).unwrap();
        assert_eq!(ids(&tabs), vec![3, 1, 2]);
        tabs.set_pinned(1, true).unwrap();
        assert_eq!(ids(&tabs), vec![3, 1, 2]);
        tabs.set_pinned(3, false).unwrap();
        assert_eq!(ids(&tabs), vec![1, 3, 2]);
    }

    #[test]
    fn unpinned_tab_cannot_move_into_pinned_block() {
        let mut tabs = open_three();
        tabs.set_pinned(1, true).unwrap();
        tabs.move_to(3, 0).unwrap();
        assert_eq!(ids(&tabs), vec![1, 3, 2]);
    }

    #[test]
    fn duplicate_copies_after_source_without_state() {
        let mut tabs = open_three();
        tabs.activate(2).unwrap();
        tabs.set_audible(2, true).unwrap();
        tabs.set_muted(2, true).unwrap();
        tabs.duplicate(2, 7).unwrap();
        assert_eq!(ids(&tabs), vec![1, 2, 7, 3]);
        let copy = tabs.tab(7).unwrap();
        assert_eq!(copy.url, "https://docs.example.com");
        assert!(!copy.audible);
        assert!(copy.muted);
        assert_eq!(copy.state.activity, TabActivity::Background);
    }

    #[test]
    fn duplicate_rejects_existing_id() {
        let mut tabs = open_three();
        assert_eq!(tabs.duplicate(1, 2), Err(TabError::DuplicateTabId));
    }

    #[test]
    fn close_selects_neighbour_and_reopen_restores_index() {
        let mut tabs = open_three();
        tabs.activate(2).unwrap();
        tabs.close(2).unwrap();
        assert_eq!(tabs.active(), Some(3));
        assert_eq!(tabs.reopen_last(), Some(2));
        assert_eq!(ids(&tabs), vec![1, 2, 3]);
        assert_eq!(tabs.active(), Some(2));
    }

    #[test]
    fn closed_history_is_bounded() {
        let mut tabs = strip();
        for id in 0..(MAX_CLOSED_HISTORY as u64 + 5) {
            tabs.open(id, "Page", "https://example.com").unwrap();
            tabs.close(id).unwrap();
        }
        assert_eq!(tabs.closed_count(), MAX_CLOSED_HISTORY);
        let mut restored = 0;
        while tabs.reopen_last().is_some() {
            restored += 1;
        }
        assert_eq!(restored, MAX_CLOSED_HISTORY);
    }

    #[test]
    fn closing_last_group_member_removes_the_group() {
        let mut tabs = open_three();
        let group = tabs.create_group("Research", GroupColor::Blue).unwrap();
        tabs.add_to_group(2, group).unwrap();
        tabs.close(2).unwrap();
        assert!(tabs.groups().is_empty());
    }

    #[test]
    fn reopen_restores_group_and_membership() {
        let mut tabs = open_three();
        let group = tabs.create_group("Research", GroupColor::Blue).unwrap();
        tabs.add_to_group(2, group).unwrap();
        tabs.close(2).unwrap();
        assert_eq!(tabs.reopen_last(), Some(2));
        assert_eq!(tabs.groups().len(), 1);
        assert_eq!(tabs.group_of(2), Some(group));
    }

    #[test]
    fn removing_the_last_member_prunes_group() {
        let mut tabs = open_three();
        let group = tabs.create_group("Research", GroupColor::Blue).unwrap();
        tabs.add_to_group(2, group).unwrap();
        tabs.remove_from_group(2).unwrap();
        assert!(tabs.groups().is_empty());
    }

    #[test]
    fn group_names_are_unique_and_validated() {
        let mut tabs = strip();
        tabs.create_group("Research", GroupColor::Blue).unwrap();
        assert_eq!(
            tabs.create_group(" research ", GroupColor::Red),
            Err(TabError::GroupNameInUse)
        );
        assert_eq!(
            tabs.create_group("   ", GroupColor::Red),
            Err(TabError::InvalidGroupName)
        );
        assert_eq!(
            tabs.create_group("a\nb", GroupColor::Red),
            Err(TabError::InvalidGroupName)
        );
    }

    #[test]
    fn search_matches_title_url_and_group() {
        let mut tabs = open_three();
        let group = tabs.create_group("Research", GroupColor::Blue).unwrap();
        tabs.add_to_group(3, group).unwrap();
        assert_eq!(tabs.search("DOCS"), vec![2]);
        assert_eq!(tabs.search("research"), vec![3]);
        assert_eq!(tabs.search("example.com"), vec![1, 2, 3]);
        assert!(tabs.search("   ").is_empty());
    }

    #[test]
    fn media_indicators_and_counts() {
        let mut tabs = open_three();
        assert_eq!(tabs.tab(1).unwrap().indicator(), MediaIndicator::None);
        tabs.set_audible(1, true).unwrap();
        assert_eq!(tabs.tab(1).unwrap().indicator(), MediaIndicator::Playing);
        assert_eq!(tabs.audible_count(), 1);
        assert!(tabs.toggle_mute(1).unwrap());
        assert_eq!(tabs.tab(1).unwrap().indicator(), MediaIndicator::Muted);
        assert_eq!(tabs.audible_count(), 0);
        assert_eq!(tabs.muted_count(), 1);
    }

    #[test]
    fn invalid_input_is_rejected() {
        let mut tabs = strip();
        assert_eq!(
            tabs.open(1, "Bad", "https://example.com\n"),
            Err(TabError::InvalidUrl)
        );
        assert_eq!(
            tabs.open(2, "a\tb", "https://example.com"),
            Err(TabError::InvalidTitle)
        );
        assert_eq!(tabs.open(3, "Ok", ""), Err(TabError::InvalidUrl));
        assert!(tabs.is_empty());
    }

    #[test]
    fn unknown_ids_are_reported() {
        let mut tabs = strip();
        assert_eq!(tabs.activate(9), Err(TabError::UnknownTab));
        assert_eq!(tabs.close(9), Err(TabError::UnknownTab));
        assert_eq!(tabs.set_pinned(9, true), Err(TabError::UnknownTab));
        assert!(tabs.reopen_last().is_none());
    }
}
