#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum TabActivity {
    Active,
    Recent,
    Background,
    Suspended,
    Restoring,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct TabState {
    pub id: u64,
    pub activity: TabActivity,
    pub has_unsaved_form_data: bool,
    pub is_playing_audio: bool,
    pub has_active_download: bool,
}

impl TabState {
    /// Conservative eligibility check only; it does not suspend or discard a tab.
    pub fn eligible_for_suspension(&self) -> bool {
        self.activity == TabActivity::Background
            && !self.has_unsaved_form_data
            && !self.is_playing_audio
            && !self.has_active_download
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn background_tab() -> TabState {
        TabState {
            id: 1,
            activity: TabActivity::Background,
            has_unsaved_form_data: false,
            is_playing_audio: false,
            has_active_download: false,
        }
    }

    #[test]
    fn ordinary_background_tab_is_eligible() {
        assert!(background_tab().eligible_for_suspension());
    }

    #[test]
    fn protects_unsaved_form_data() {
        let mut tab = background_tab();
        tab.has_unsaved_form_data = true;
        assert!(!tab.eligible_for_suspension());
    }

    #[test]
    fn protects_audio_and_downloads() {
        let mut audio = background_tab();
        audio.is_playing_audio = true;
        assert!(!audio.eligible_for_suspension());

        let mut download = background_tab();
        download.has_active_download = true;
        assert!(!download.eligible_for_suspension());
    }

    #[test]
    fn only_background_tabs_are_eligible() {
        for activity in [
            TabActivity::Active,
            TabActivity::Recent,
            TabActivity::Suspended,
            TabActivity::Restoring,
        ] {
            let mut tab = background_tab();
            tab.activity = activity;
            assert!(
                !tab.eligible_for_suspension(),
                "{activity:?} tab was eligible"
            );
        }
    }
}
