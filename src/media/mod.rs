//! Picture-in-Picture policy and floating-window placement.
//!
//! The policy is pure: it decides whether a `requestPictureInPicture` call and
//! an automatic entry are acceptable. Window placement stays inside the work
//! area reported by the shell, including negative coordinates.

pub const MIN_PIP_WIDTH: u32 = 160;
pub const MAX_PIP_WIDTH: u32 = 960;
pub const MIN_PIP_HEIGHT: u32 = 90;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum PipDeny {
    NoVideo,
    NotPlaying,
    ProtectedContent,
    MissingGesture,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct PipRequest {
    pub has_video: bool,
    pub playing: bool,
    pub drm_protected: bool,
    pub user_gesture: bool,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct PipPolicy {
    pub allow_protected: bool,
    pub auto_picture_in_picture: bool,
}

impl Default for PipPolicy {
    fn default() -> Self {
        Self {
            allow_protected: false,
            auto_picture_in_picture: false,
        }
    }
}

impl PipPolicy {
    pub fn evaluate(&self, request: PipRequest) -> Result<(), PipDeny> {
        if !request.has_video {
            return Err(PipDeny::NoVideo);
        }
        if !request.playing {
            return Err(PipDeny::NotPlaying);
        }
        if request.drm_protected && !self.allow_protected {
            return Err(PipDeny::ProtectedContent);
        }
        if !request.user_gesture && !self.auto_picture_in_picture {
            return Err(PipDeny::MissingGesture);
        }
        Ok(())
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Rect {
    pub x: i32,
    pub y: i32,
    pub width: u32,
    pub height: u32,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct PipWindow {
    pub x: i32,
    pub y: i32,
    pub width: u32,
    pub height: u32,
    pub always_on_top: bool,
}

impl PipWindow {
    pub fn new(width: u32) -> Self {
        let width = width.clamp(MIN_PIP_WIDTH, MAX_PIP_WIDTH);
        Self {
            x: 0,
            y: 0,
            width,
            height: height_for(width),
            always_on_top: true,
        }
    }

    pub fn set_width(&mut self, width: u32) {
        self.width = width.clamp(MIN_PIP_WIDTH, MAX_PIP_WIDTH);
        self.height = height_for(self.width);
    }

    pub fn place_bottom_right(&mut self, screen: Rect, margin: i32) {
        let margin = margin.max(0);
        self.x = screen.x + screen.width as i32 - self.width as i32 - margin;
        self.y = screen.y + screen.height as i32 - self.height as i32 - margin;
        self.clamp_to(screen);
    }

    pub fn clamp_to(&mut self, screen: Rect) {
        self.x = clamp_axis(self.x, self.width, screen.x, screen.width);
        self.y = clamp_axis(self.y, self.height, screen.y, screen.height);
    }
}

fn height_for(width: u32) -> u32 {
    ((width as u64 * 9 / 16) as u32).max(MIN_PIP_HEIGHT)
}

fn clamp_axis(position: i32, size: u32, start: i32, extent: u32) -> i32 {
    let latest = start + extent as i32 - size as i32;
    if latest < start {
        start
    } else {
        position.clamp(start, latest)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn request() -> PipRequest {
        PipRequest {
            has_video: true,
            playing: true,
            drm_protected: false,
            user_gesture: true,
        }
    }

    const SCREEN: Rect = Rect {
        x: 0,
        y: 0,
        width: 1920,
        height: 1080,
    };

    #[test]
    fn allows_playing_video_after_a_gesture() {
        assert_eq!(PipPolicy::default().evaluate(request()), Ok(()));
    }

    #[test]
    fn denies_missing_media_conditions() {
        let policy = PipPolicy::default();
        let mut candidate = request();
        candidate.has_video = false;
        assert_eq!(policy.evaluate(candidate), Err(PipDeny::NoVideo));

        let mut candidate = request();
        candidate.playing = false;
        assert_eq!(policy.evaluate(candidate), Err(PipDeny::NotPlaying));

        let mut candidate = request();
        candidate.user_gesture = false;
        assert_eq!(policy.evaluate(candidate), Err(PipDeny::MissingGesture));
    }

    #[test]
    fn protected_content_is_opt_in() {
        let mut candidate = request();
        candidate.drm_protected = true;
        assert_eq!(
            PipPolicy::default().evaluate(candidate),
            Err(PipDeny::ProtectedContent)
        );
        let permissive = PipPolicy {
            allow_protected: true,
            auto_picture_in_picture: false,
        };
        assert_eq!(permissive.evaluate(candidate), Ok(()));
    }

    #[test]
    fn automatic_entry_does_not_require_a_gesture() {
        let policy = PipPolicy {
            allow_protected: false,
            auto_picture_in_picture: true,
        };
        let mut candidate = request();
        candidate.user_gesture = false;
        assert_eq!(policy.evaluate(candidate), Ok(()));
    }

    #[test]
    fn window_keeps_a_sixteen_by_nine_shape() {
        let window = PipWindow::new(400);
        assert_eq!(window.width, 400);
        assert_eq!(window.height, 225);
        assert!(PipWindow::new(0).width == MIN_PIP_WIDTH);
        assert!(PipWindow::new(99_999).width == MAX_PIP_WIDTH);
    }

    #[test]
    fn places_in_the_bottom_right_with_a_margin() {
        let mut window = PipWindow::new(400);
        window.place_bottom_right(SCREEN, 20);
        assert_eq!(window.x, 1920 - 400 - 20);
        assert_eq!(window.y, 1080 - 225 - 20);
    }

    #[test]
    fn clamps_to_negative_and_small_work_areas() {
        let mut window = PipWindow::new(400);
        window.x = -500;
        window.y = 5000;
        window.clamp_to(SCREEN);
        assert_eq!((window.x, window.y), (0, 1080 - 225));

        let small = Rect {
            x: -1280,
            y: -200,
            width: 800,
            height: 600,
        };
        window.place_bottom_right(small, 16);
        assert!(window.x >= small.x && window.y >= small.y);
        assert!(window.x + window.width as i32 <= small.x + small.width as i32);
        assert!(window.y + window.height as i32 <= small.y + small.height as i32);
    }
}
