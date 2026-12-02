// Liquid motion engine.
// Professional animations with hardware-accelerated composition.

use crate::liquid::{c_float, c_int};

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct AnimTiming {
    pub hover_ms: c_int,
    pub press_ms: c_int,
    pub open_ms: c_int,
    pub close_ms: c_int,
    pub transition_ms: c_int,
    pub tab_switch_ms: c_int,
    pub theme_change_ms: c_int,
}

impl AnimTiming {
    pub fn new(reduced_motion: bool) -> Self {
        if reduced_motion {
            Self {
                hover_ms: 0,
                press_ms: 0,
                open_ms: 0,
                close_ms: 0,
                transition_ms: 0,
                tab_switch_ms: 0,
                theme_change_ms: 0,
            }
        } else {
            Self {
                hover_ms: 80,
                press_ms: 50,
                open_ms: 150,
                close_ms: 120,
                transition_ms: 200,
                tab_switch_ms: 100,
                theme_change_ms: 300,
            }
        }
    }
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub enum Easing {
    Linear = 0,
    EaseOut = 1,
    EaseInOut = 2,
    EaseOutCubic = 3,
    EaseOutQuart = 4,
}

impl Easing {
    pub fn apply(&self, t: f32) -> f32 {
        match self {
            Easing::Linear => t,
            Easing::EaseOut => 1.0 - (1.0 - t) * (1.0 - t),
            Easing::EaseInOut => {
                if t < 0.5 {
                    2.0 * t * t
                } else {
                    1.0 - 2.0 * (1.0 - t) * (1.0 - t)
                }
            }
            Easing::EaseOutCubic => 1.0 - (1.0 - t).powi(3),
            Easing::EaseOutQuart => 1.0 - (1.0 - t).powi(4),
        }
    }
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct Animation {
    pub start_time: u64,      // milliseconds since epoch
    pub duration_ms: c_int,
    pub easing: Easing,
    pub from_value: c_float,
    pub to_value: c_float,
    pub current_value: c_float,
    pub active: c_int,
}

impl Animation {
    pub fn new(duration_ms: c_int, easing: Easing, from: c_float, to: c_float) -> Self {
        Self {
            start_time: 0,
            duration_ms,
            easing,
            from_value: from,
            to_value: to,
            current_value: from,
            active: 0,
        }
    }

    pub fn start(&mut self, now_ms: u64) {
        self.start_time = now_ms;
        self.active = 1;
        self.current_value = self.from_value;
    }

    pub fn update(&mut self, now_ms: u64) -> bool {
        if self.active == 0 {
            return false;
        }
        let elapsed = now_ms.saturating_sub(self.start_time) as f32;
        let progress = (elapsed / self.duration_ms as f32).clamp(0.0, 1.0);
        let eased = self.easing.apply(progress);
        self.current_value = self.from_value + (self.to_value - self.from_value) * eased;
        if progress >= 1.0 {
            self.active = 0;
            self.current_value = self.to_value;
            return true; // completed
        }
        false
    }

    pub fn value(&self) -> c_float {
        self.current_value
    }

    pub fn is_active(&self) -> bool {
        self.active != 0
    }
}

// Centralized animation registry for components
#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct ComponentAnimations {
    pub hover: Animation,
    pub press: Animation,
    pub open: Animation,
    pub close: Animation,
    pub focus: Animation,
    pub selection: Animation,
    pub theme_transition: Animation,
}

impl Default for ComponentAnimations {
    fn default() -> Self {
        let timing = AnimTiming::new(false);
        Self {
            hover: Animation::new(timing.hover_ms, Easing::EaseOut, 0.0, 1.0),
            press: Animation::new(timing.press_ms, Easing::EaseOut, 1.0, 0.5),
            open: Animation::new(timing.open_ms, Easing::EaseOutCubic, 0.0, 1.0),
            close: Animation::new(timing.close_ms, Easing::EaseOutCubic, 1.0, 0.0),
            focus: Animation::new(timing.transition_ms, Easing::EaseOut, 0.0, 1.0),
            selection: Animation::new(timing.tab_switch_ms, Easing::EaseOut, 0.0, 1.0),
            theme_transition: Animation::new(timing.theme_change_ms, Easing::EaseInOut, 0.0, 1.0),
        }
    }
}
