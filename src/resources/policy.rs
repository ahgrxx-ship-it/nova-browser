use crate::tabs::state::TabState;

/// Pure policy decision. It does not interact with OS processes or browser renderers.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum ResourcePressure {
    Normal,
    Elevated,
    Critical,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum BackgroundAction {
    KeepRunning,
    ConsiderSuspension,
}

pub fn action_for_background_tab(
    pressure: ResourcePressure,
    tab: &TabState,
) -> BackgroundAction {
    if pressure != ResourcePressure::Normal && tab.eligible_for_suspension() {
        BackgroundAction::ConsiderSuspension
    } else {
        BackgroundAction::KeepRunning
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::tabs::state::TabActivity;

    fn safe_background() -> TabState {
        TabState {
            id: 1,
            activity: TabActivity::Background,
            has_unsaved_form_data: false,
            is_playing_audio: false,
            has_active_download: false,
        }
    }

    #[test]
    fn only_considers_suspension_under_pressure() {
        assert_eq!(
            action_for_background_tab(ResourcePressure::Normal, &safe_background()),
            BackgroundAction::KeepRunning
        );
        assert_eq!(
            action_for_background_tab(ResourcePressure::Elevated, &safe_background()),
            BackgroundAction::ConsiderSuspension
        );
    }

    #[test]
    fn critical_pressure_still_protects_user_work() {
        let mut tab = safe_background();
        tab.has_unsaved_form_data = true;
        assert_eq!(
            action_for_background_tab(ResourcePressure::Critical, &tab),
            BackgroundAction::KeepRunning
        );
    }

    #[test]
    fn active_tab_is_never_suspended() {
        let mut tab = safe_background();
        tab.activity = TabActivity::Active;
        assert_eq!(
            action_for_background_tab(ResourcePressure::Critical, &tab),
            BackgroundAction::KeepRunning
        );
    }
}
