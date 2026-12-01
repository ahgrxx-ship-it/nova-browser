// Liquid accessibility - stub for compilation.
// WCAG 2.1 AA compliance, UI Automation support, high contrast, reduced motion.

use crate::liquid::{c_int, c_float};

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct AccessibilityPrefs {
    pub high_contrast: c_int,
    pub reduced_motion: c_int,
    pub screen_reader: c_int,
    pub focus_indicator: c_int,
    pub text_scaling: c_float,
    pub dpi: c_int,
}

impl Default for AccessibilityPrefs {
    fn default() -> Self {
        Self {
            high_contrast: 0,
            reduced_motion: 0,
            screen_reader: 0,
            focus_indicator: 1,
            text_scaling: 1.0,
            dpi: 96,
        }
    }
}

impl AccessibilityPrefs {
    pub fn from_system() -> Self {
        Self::default()
    }
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct AccessibleState {
    pub focusable: c_int,
    pub focused: c_int,
    pub selected: c_int,
    pub pressed: c_int,
    pub disabled: c_int,
    pub expanded: c_int,
    pub checked: c_int,
    pub hidden: c_int,
    pub required: c_int,
    pub invalid: c_int,
    pub readonly: c_int,
    pub multiline: c_int,
    pub multiselectable: c_int,
}

impl Default for AccessibleState {
    fn default() -> Self {
        Self {
            focusable: 1,
            focused: 0,
            selected: 0,
            pressed: 0,
            disabled: 0,
            expanded: 0,
            checked: 0,
            hidden: 0,
            required: 0,
            invalid: 0,
            readonly: 0,
            multiline: 0,
            multiselectable: 0,
        }
    }
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct AccessibleRole {
    pub role: c_int,
    pub level: c_int,
    pub pos_in_set: c_int,
    pub size_of_set: c_int,
}

pub const ROLE_BUTTON: c_int = 0;
pub const ROLE_LINK: c_int = 1;
pub const ROLE_TAB: c_int = 2;
pub const ROLE_TAB_LIST: c_int = 3;
pub const ROLE_MENU: c_int = 4;
pub const ROLE_MENU_ITEM: c_int = 5;
pub const ROLE_DIALOG: c_int = 6;
pub const ROLE_TOOLTIP: c_int = 7;
pub const ROLE_TEXT: c_int = 8;
pub const ROLE_EDIT: c_int = 9;
pub const ROLE_SLIDER: c_int = 10;
pub const ROLE_TOGGLE: c_int = 11;
pub const ROLE_SCROLLBAR: c_int = 12;
pub const ROLE_SEPARATOR: c_int = 13;
pub const ROLE_GROUP: c_int = 14;

#[no_mangle]
pub extern "C" fn nort_liquid_accessibility_prefs() -> AccessibilityPrefs {
    AccessibilityPrefs::from_system()
}

#[no_mangle]
pub extern "C" fn nort_liquid_reduced_motion() -> c_int {
    0
}

#[no_mangle]
pub extern "C" fn nort_liquid_high_contrast() -> c_int {
    0
}
