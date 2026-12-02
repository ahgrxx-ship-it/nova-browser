//! Split-view layout maths. Ratios are permille (tenths of a percent) so the
//! model stays integer-only and deterministic across DPI changes.

pub const MIN_PANE_PX: u32 = 240;
pub const MIN_RATIO: u16 = 200;
pub const MAX_RATIO: u16 = 800;
pub const DEFAULT_RATIO: u16 = 500;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum SplitOrientation {
    SideBySide,
    Stacked,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum SplitError {
    SameTab,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct SplitLayout {
    pub orientation: SplitOrientation,
    pub ratio_permille: u16,
    pub primary: u64,
    pub secondary: Option<u64>,
}

impl SplitLayout {
    pub fn new(primary: u64) -> Self {
        Self {
            orientation: SplitOrientation::SideBySide,
            ratio_permille: DEFAULT_RATIO,
            primary,
            secondary: None,
        }
    }

    pub fn is_split(&self) -> bool {
        self.secondary.is_some()
    }

    pub fn open_secondary(&mut self, id: u64) -> Result<(), SplitError> {
        if id == self.primary {
            return Err(SplitError::SameTab);
        }
        self.secondary = Some(id);
        Ok(())
    }

    pub fn close_secondary(&mut self) -> Option<u64> {
        self.secondary.take()
    }

    pub fn toggle_orientation(&mut self) {
        self.orientation = match self.orientation {
            SplitOrientation::SideBySide => SplitOrientation::Stacked,
            SplitOrientation::Stacked => SplitOrientation::SideBySide,
        };
    }

    pub fn set_ratio(&mut self, permille: u16) {
        self.ratio_permille = permille.clamp(MIN_RATIO, MAX_RATIO);
    }

    pub fn adjust_ratio(&mut self, delta: i32) {
        let value = i32::from(self.ratio_permille) + delta;
        self.ratio_permille = value.clamp(i32::from(MIN_RATIO), i32::from(MAX_RATIO)) as u16;
    }

    pub fn panes(&self) -> Vec<u64> {
        let mut panes = vec![self.primary];
        if let Some(secondary) = self.secondary {
            panes.push(secondary);
        }
        panes
    }

    /// Splits `total_px` honouring the minimum pane size. Returns `None` when
    /// there is no secondary pane or no room for two usable panes.
    pub fn split_pixels(&self, total_px: u32) -> Option<(u32, u32)> {
        self.secondary?;
        if total_px < MIN_PANE_PX * 2 {
            return None;
        }
        let raw = (u64::from(total_px) * u64::from(self.ratio_permille) / 1000) as u32;
        let first = raw.clamp(MIN_PANE_PX, total_px - MIN_PANE_PX);
        Some((first, total_px - first))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn starts_as_a_single_pane() {
        let layout = SplitLayout::new(1);
        assert!(!layout.is_split());
        assert_eq!(layout.panes(), vec![1]);
        assert_eq!(layout.split_pixels(1200), None);
    }

    #[test]
    fn opening_and_closing_the_secondary_pane() {
        let mut layout = SplitLayout::new(1);
        layout.open_secondary(2).unwrap();
        assert!(layout.is_split());
        assert_eq!(layout.panes(), vec![1, 2]);
        assert_eq!(layout.open_secondary(1), Err(SplitError::SameTab));
        assert_eq!(layout.close_secondary(), Some(2));
        assert!(!layout.is_split());
    }

    #[test]
    fn ratio_is_clamped() {
        let mut layout = SplitLayout::new(1);
        layout.set_ratio(50);
        assert_eq!(layout.ratio_permille, MIN_RATIO);
        layout.set_ratio(990);
        assert_eq!(layout.ratio_permille, MAX_RATIO);
        layout.set_ratio(DEFAULT_RATIO);
        layout.adjust_ratio(-1000);
        assert_eq!(layout.ratio_permille, MIN_RATIO);
    }

    #[test]
    fn pixels_respect_minimum_pane_width() {
        let mut layout = SplitLayout::new(1);
        layout.open_secondary(2).unwrap();
        layout.set_ratio(MAX_RATIO);
        let (first, second) = layout.split_pixels(1000).unwrap();
        assert_eq!(first + second, 1000);
        assert!(first >= MIN_PANE_PX && second >= MIN_PANE_PX);

        layout.set_ratio(MIN_RATIO);
        let (first, second) = layout.split_pixels(1000).unwrap();
        assert!(first >= MIN_PANE_PX && second >= MIN_PANE_PX);
        assert_eq!(layout.split_pixels(MIN_PANE_PX * 2 - 1), None);
    }

    #[test]
    fn orientation_toggles() {
        let mut layout = SplitLayout::new(1);
        assert_eq!(layout.orientation, SplitOrientation::SideBySide);
        layout.toggle_orientation();
        assert_eq!(layout.orientation, SplitOrientation::Stacked);
    }
}
