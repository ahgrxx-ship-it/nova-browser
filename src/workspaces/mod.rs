//! Workspace sets group tabs into named, switchable contexts.

pub const MAX_WORKSPACES: usize = 12;
pub const MAX_NAME_BYTES: usize = 48;

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Workspace {
    pub id: u64,
    pub name: String,
    pub tabs: Vec<u64>,
    pub active_tab: Option<u64>,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum WorkspaceError {
    LimitReached,
    InvalidLimit,
    InvalidName,
    DuplicateName,
    UnknownWorkspace,
    LastWorkspace,
    TabNotInWorkspace,
}

#[derive(Debug)]
pub struct WorkspaceSet {
    workspaces: Vec<Workspace>,
    active: u64,
    next_id: u64,
    limit: usize,
}

impl WorkspaceSet {
    pub fn new(limit: usize) -> Result<Self, WorkspaceError> {
        if limit == 0 || limit > MAX_WORKSPACES {
            return Err(WorkspaceError::InvalidLimit);
        }
        let mut set = Self {
            workspaces: Vec::new(),
            active: 0,
            next_id: 1,
            limit,
        };
        set.active = set.create("General")?;
        Ok(set)
    }

    pub fn workspaces(&self) -> &[Workspace] {
        &self.workspaces
    }

    pub fn len(&self) -> usize {
        self.workspaces.len()
    }

    pub fn is_empty(&self) -> bool {
        self.workspaces.is_empty()
    }

    pub fn limit(&self) -> usize {
        self.limit
    }

    pub fn active_id(&self) -> u64 {
        self.active
    }

    pub fn active(&self) -> Option<&Workspace> {
        self.workspaces.iter().find(|item| item.id == self.active)
    }

    pub fn workspace(&self, id: u64) -> Option<&Workspace> {
        self.workspaces.iter().find(|item| item.id == id)
    }

    pub fn create(&mut self, name: &str) -> Result<u64, WorkspaceError> {
        if self.workspaces.len() >= self.limit {
            return Err(WorkspaceError::LimitReached);
        }
        let name = validate_name(name)?;
        if self.has_name(&name, None) {
            return Err(WorkspaceError::DuplicateName);
        }
        let id = self.next_id;
        self.next_id += 1;
        self.workspaces.push(Workspace {
            id,
            name,
            tabs: Vec::new(),
            active_tab: None,
        });
        if self.workspaces.len() == 1 {
            self.active = id;
        }
        Ok(id)
    }

    pub fn rename(&mut self, id: u64, name: &str) -> Result<(), WorkspaceError> {
        let name = validate_name(name)?;
        if self.has_name(&name, Some(id)) {
            return Err(WorkspaceError::DuplicateName);
        }
        let target = self
            .workspaces
            .iter_mut()
            .find(|item| item.id == id)
            .ok_or(WorkspaceError::UnknownWorkspace)?;
        target.name = name;
        Ok(())
    }

    pub fn remove(&mut self, id: u64) -> Result<(), WorkspaceError> {
        if self.workspaces.len() <= 1 {
            return Err(WorkspaceError::LastWorkspace);
        }
        let index = self
            .workspaces
            .iter()
            .position(|item| item.id == id)
            .ok_or(WorkspaceError::UnknownWorkspace)?;
        self.workspaces.remove(index);
        if self.active == id {
            let next = &self.workspaces[index.min(self.workspaces.len() - 1)];
            self.active = next.id;
        }
        Ok(())
    }

    pub fn switch(&mut self, id: u64) -> Result<(), WorkspaceError> {
        if !self.workspaces.iter().any(|item| item.id == id) {
            return Err(WorkspaceError::UnknownWorkspace);
        }
        self.active = id;
        Ok(())
    }

    /// Places a tab in a workspace, removing it from any other workspace.
    pub fn assign_tab(&mut self, workspace_id: u64, tab_id: u64) -> Result<(), WorkspaceError> {
        if !self.workspaces.iter().any(|item| item.id == workspace_id) {
            return Err(WorkspaceError::UnknownWorkspace);
        }
        for workspace in &mut self.workspaces {
            workspace.tabs.retain(|id| *id != tab_id);
            if workspace.active_tab == Some(tab_id) {
                workspace.active_tab = workspace.tabs.first().copied();
            }
        }
        if let Some(workspace) = self
            .workspaces
            .iter_mut()
            .find(|item| item.id == workspace_id)
        {
            workspace.tabs.push(tab_id);
            if workspace.active_tab.is_none() {
                workspace.active_tab = Some(tab_id);
            }
        }
        Ok(())
    }

    pub fn remove_tab(&mut self, tab_id: u64) {
        for workspace in &mut self.workspaces {
            workspace.tabs.retain(|id| *id != tab_id);
            if workspace.active_tab == Some(tab_id) {
                workspace.active_tab = workspace.tabs.first().copied();
            }
        }
    }

    pub fn set_active_tab(&mut self, workspace_id: u64, tab_id: u64) -> Result<(), WorkspaceError> {
        let workspace = self
            .workspaces
            .iter_mut()
            .find(|item| item.id == workspace_id)
            .ok_or(WorkspaceError::UnknownWorkspace)?;
        if !workspace.tabs.contains(&tab_id) {
            return Err(WorkspaceError::TabNotInWorkspace);
        }
        workspace.active_tab = Some(tab_id);
        Ok(())
    }

    fn has_name(&self, name: &str, except: Option<u64>) -> bool {
        self.workspaces
            .iter()
            .any(|item| Some(item.id) != except && item.name.eq_ignore_ascii_case(name))
    }
}

fn validate_name(name: &str) -> Result<String, WorkspaceError> {
    let name = name.trim();
    if name.is_empty() || name.len() > MAX_NAME_BYTES || name.chars().any(char::is_control) {
        return Err(WorkspaceError::InvalidName);
    }
    Ok(name.to_owned())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn starts_with_general_workspace() {
        let set = WorkspaceSet::new(4).unwrap();
        assert_eq!(set.len(), 1);
        assert_eq!(set.active().unwrap().name, "General");
    }

    #[test]
    fn rejects_invalid_limits() {
        assert_eq!(
            WorkspaceSet::new(0).unwrap_err(),
            WorkspaceError::InvalidLimit
        );
        assert_eq!(
            WorkspaceSet::new(MAX_WORKSPACES + 1).unwrap_err(),
            WorkspaceError::InvalidLimit
        );
    }

    #[test]
    fn create_and_switch() {
        let mut set = WorkspaceSet::new(4).unwrap();
        let work = set.create("Work").unwrap();
        set.switch(work).unwrap();
        assert_eq!(set.active_id(), work);
        assert_eq!(set.active().unwrap().name, "Work");
        assert_eq!(set.switch(99), Err(WorkspaceError::UnknownWorkspace));
    }

    #[test]
    fn validates_and_deduplicates_names() {
        let mut set = WorkspaceSet::new(4).unwrap();
        set.create("Work").unwrap();
        assert_eq!(set.create(" work "), Err(WorkspaceError::DuplicateName));
        assert_eq!(set.create("  "), Err(WorkspaceError::InvalidName));
        assert_eq!(set.create("a\nb"), Err(WorkspaceError::InvalidName));
        let id = set.workspaces()[1].id;
        set.rename(id, "General").unwrap_err();
        set.rename(id, "Studio").unwrap();
        assert_eq!(set.workspace(id).unwrap().name, "Studio");
    }

    #[test]
    fn enforces_limit_and_keeps_one_workspace() {
        let mut set = WorkspaceSet::new(2).unwrap();
        let general = set.active_id();
        assert_eq!(set.remove(general), Err(WorkspaceError::LastWorkspace));
        let work = set.create("Work").unwrap();
        assert_eq!(set.create("Play"), Err(WorkspaceError::LimitReached));
        set.remove(work).unwrap();
        assert_eq!(set.len(), 1);
        assert_eq!(set.active_id(), general);
    }

    #[test]
    fn a_tab_belongs_to_only_one_workspace() {
        let mut set = WorkspaceSet::new(4).unwrap();
        let general = set.active_id();
        let work = set.create("Work").unwrap();
        set.assign_tab(general, 10).unwrap();
        set.assign_tab(general, 11).unwrap();
        set.assign_tab(work, 10).unwrap();
        assert_eq!(set.workspace(general).unwrap().tabs, vec![11]);
        assert_eq!(set.workspace(general).unwrap().active_tab, Some(11));
        assert_eq!(set.workspace(work).unwrap().tabs, vec![10]);
        assert_eq!(set.workspace(work).unwrap().active_tab, Some(10));
    }

    #[test]
    fn active_tab_must_be_a_member() {
        let mut set = WorkspaceSet::new(4).unwrap();
        let general = set.active_id();
        assert_eq!(
            set.set_active_tab(general, 5),
            Err(WorkspaceError::TabNotInWorkspace)
        );
        set.assign_tab(general, 5).unwrap();
        set.assign_tab(general, 6).unwrap();
        set.set_active_tab(general, 6).unwrap();
        assert_eq!(set.workspace(general).unwrap().active_tab, Some(6));
        set.remove_tab(6);
        assert_eq!(set.workspace(general).unwrap().active_tab, Some(5));
    }
}
