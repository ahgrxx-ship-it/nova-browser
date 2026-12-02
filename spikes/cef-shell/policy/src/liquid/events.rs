// Liquid event system - stub for compilation.
// Input handling, focus management, keyboard navigation, gesture recognition.

use crate::liquid::{c_float, c_int, PointF, RectF};

#[repr(C)]
#[derive(Debug, Copy, Clone, PartialEq)]
pub enum EventType {
    MouseMove = 0,
    MouseDown = 1,
    MouseUp = 2,
    MouseWheel = 3,
    KeyDown = 4,
    KeyUp = 5,
    KeyChar = 6,
    FocusGained = 7,
    FocusLost = 8,
    TouchStart = 9,
    TouchMove = 10,
    TouchEnd = 11,
    GesturePan = 12,
    GestureZoom = 13,
    GestureRotate = 14,
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub enum MouseButton {
    None = 0,
    Left = 1,
    Right = 2,
    Middle = 3,
    X1 = 4,
    X2 = 5,
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct InputEvent {
    pub event_type: EventType,
    pub position: PointF,
    pub button: MouseButton,
    pub key_code: c_int,
    pub modifiers: KeyModifiers,
    pub timestamp: u64,
    pub handled: c_int,
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct KeyModifiers {
    pub shift: c_int,
    pub control: c_int,
    pub alt: c_int,
    pub meta: c_int,
}

impl Default for KeyModifiers {
    fn default() -> Self {
        Self {
            shift: 0,
            control: 0,
            alt: 0,
            meta: 0,
        }
    }
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct FocusManager {
    pub focused_window: isize,
    pub focus_chain: [isize; 16],
    pub chain_length: c_int,
    pub tab_order: [isize; 64],
    pub tab_count: c_int,
}

impl Default for FocusManager {
    fn default() -> Self {
        Self {
            focused_window: 0,
            focus_chain: [0; 16],
            chain_length: 0,
            tab_order: [0; 64],
            tab_count: 0,
        }
    }
}

impl FocusManager {
    pub fn set_focus(&mut self, hwnd: isize) {
        self.focused_window = hwnd;
    }

    pub fn advance_focus(&mut self, backward: bool) -> Option<isize> {
        if self.tab_count == 0 {
            return None;
        }

        let idx = self
            .tab_order
            .iter()
            .position(|&w| w == self.focused_window)
            .unwrap_or(0);
        let tab_count = self.tab_count as usize;
        let next = if backward {
            (idx + tab_count - 1) % tab_count
        } else {
            (idx + 1) % tab_count
        };
        self.focused_window = self.tab_order[next];
        Some(self.focused_window)
    }

    pub fn register_tab_stop(&mut self, hwnd: isize) {
        if self.tab_count < 64 && !self.tab_order[..self.tab_count as usize].contains(&hwnd) {
            self.tab_order[self.tab_count as usize] = hwnd;
            self.tab_count += 1;
        }
    }

    pub fn unregister_tab_stop(&mut self, hwnd: isize) {
        if let Some(pos) = self.tab_order[..self.tab_count as usize]
            .iter()
            .position(|&w| w == hwnd)
        {
            for i in pos..self.tab_count as usize - 1 {
                self.tab_order[i] = self.tab_order[i + 1];
            }
            self.tab_count -= 1;
        }
    }
}

// Keyboard shortcuts - stub key codes
const VK_T: c_int = 0x54;
const VK_W: c_int = 0x57;
const VK_L: c_int = 0x4C;
const VK_J: c_int = 0x4A;
const VK_K: c_int = 0x4B;
const VK_N: c_int = 0x4E;
const VK_O: c_int = 0x4F;
const VK_P: c_int = 0x50;
const VK_S: c_int = 0x53;
const VK_F: c_int = 0x46;
const VK_R: c_int = 0x52;
const VK_TAB: c_int = 0x09;
const VK_F4: c_int = 0x73;
const VK_ESCAPE: c_int = 0x1B;
const VK_F11: c_int = 0x7A;
const VK_F12: c_int = 0x7B;
const VK_SHIFT: c_int = 0x10;
const VK_CONTROL: c_int = 0x11;
const VK_MENU: c_int = 0x12;
const VK_LWIN: c_int = 0x5B;
const VK_RWIN: c_int = 0x5C;

fn get_key_state(vk: c_int) -> i16 {
    // Stub - would call GetKeyState in real implementation
    0
}

#[no_mangle]
pub extern "C" fn nort_liquid_events_handle_shortcut(
    key: c_int,
    mods: KeyModifiers,
    out_action: *mut c_int,
) -> c_int {
    let action = match (key, mods.control, mods.shift, mods.alt) {
        (VK_T, 1, 0, 0) => 1,
        (VK_T, 1, 1, 0) => 2,
        (VK_W, 1, 0, 0) => 3,
        (VK_L, 1, 0, 0) => 4,
        (VK_J, 1, 0, 0) => 5,
        (VK_K, 1, 0, 0) => 6,
        (VK_N, 1, 0, 0) => 7,
        (VK_O, 1, 0, 0) => 8,
        (VK_P, 1, 0, 0) => 9,
        (VK_S, 1, 0, 0) => 10,
        (VK_F, 1, 0, 0) => 11,
        (VK_R, 1, 0, 0) => 12,
        (VK_TAB, 1, 0, 0) => 13,
        (VK_TAB, 1, 1, 0) => 14,
        (VK_F4, 1, 0, 0) => 15,
        (VK_F4, 0, 0, 1) => 16,
        (VK_ESCAPE, 0, 0, 0) => 17,
        (VK_F11, 0, 0, 0) => 18,
        (VK_F12, 0, 0, 0) => 19,
        _ => return 0,
    };
    unsafe {
        *out_action = action;
    }
    1
}

// Convert Windows message to InputEvent - stub
#[no_mangle]
pub extern "C" fn nort_liquid_events_from_wm_message(
    msg: u32,
    wparam: usize,
    lparam: isize,
    dpi: c_int,
    out_event: *mut crate::liquid::InputEvent,
) -> c_int {
    let mut event = crate::liquid::InputEvent {
        event_type: crate::liquid::EventType::MouseMove,
        position: crate::liquid::PointF { x: 0.0, y: 0.0 },
        button: crate::liquid::MouseButton::None,
        key_code: 0,
        modifiers: KeyModifiers {
            shift: 0,
            control: 0,
            alt: 0,
            meta: 0,
        },
        timestamp: current_time_ms(),
        handled: 0,
    };

    let dpi_scale = dpi as f32 / 96.0;

    match msg {
        0x0200 => {
            // WM_MOUSEMOVE
            event.event_type = crate::liquid::EventType::MouseMove;
            event.position = crate::liquid::PointF {
                x: (lparam as i32 & 0xFFFF) as f32 * dpi_scale,
                y: ((lparam >> 16) as i32 & 0xFFFF) as f32 * dpi_scale,
            };
        }
        0x0201 => {
            // WM_LBUTTONDOWN
            event.event_type = crate::liquid::EventType::MouseDown;
            event.button = crate::liquid::MouseButton::Left;
            event.position = crate::liquid::PointF {
                x: (lparam as i32 & 0xFFFF) as f32 * dpi_scale,
                y: ((lparam >> 16) as i32 & 0xFFFF) as f32 * dpi_scale,
            };
        }
        0x0202 => {
            // WM_LBUTTONUP
            event.event_type = crate::liquid::EventType::MouseUp;
            event.button = crate::liquid::MouseButton::Left;
            event.position = crate::liquid::PointF {
                x: (lparam as i32 & 0xFFFF) as f32 * dpi_scale,
                y: ((lparam >> 16) as i32 & 0xFFFF) as f32 * dpi_scale,
            };
        }
        0x0204 => {
            // WM_RBUTTONDOWN
            event.event_type = crate::liquid::EventType::MouseDown;
            event.button = crate::liquid::MouseButton::Right;
            event.position = crate::liquid::PointF {
                x: (lparam as i32 & 0xFFFF) as f32 * dpi_scale,
                y: ((lparam >> 16) as i32 & 0xFFFF) as f32 * dpi_scale,
            };
        }
        0x0205 => {
            // WM_RBUTTONUP
            event.event_type = crate::liquid::EventType::MouseUp;
            event.button = crate::liquid::MouseButton::Right;
            event.position = crate::liquid::PointF {
                x: (lparam as i32 & 0xFFFF) as f32 * dpi_scale,
                y: ((lparam >> 16) as i32 & 0xFFFF) as f32 * dpi_scale,
            };
        }
        0x020A => {
            // WM_MOUSEWHEEL
            event.event_type = crate::liquid::EventType::MouseWheel;
            event.position = crate::liquid::PointF {
                x: (lparam as i32 & 0xFFFF) as f32 * dpi_scale,
                y: ((lparam >> 16) as i32 & 0xFFFF) as f32 * dpi_scale,
            };
            event.key_code = (wparam >> 16) as i32;
        }
        0x0100 => {
            // WM_KEYDOWN
            event.event_type = crate::liquid::EventType::KeyDown;
            event.key_code = wparam as i32;
        }
        0x0101 => {
            // WM_KEYUP
            event.event_type = crate::liquid::EventType::KeyUp;
            event.key_code = wparam as i32;
        }
        0x0102 => {
            // WM_CHAR
            event.event_type = crate::liquid::EventType::KeyChar;
            event.key_code = wparam as i32;
        }
        0x0007 => {
            // WM_SETFOCUS
            event.event_type = crate::liquid::EventType::FocusGained;
        }
        0x0008 => {
            // WM_KILLFOCUS
            event.event_type = crate::liquid::EventType::FocusLost;
        }
        _ => return 0,
    }

    unsafe {
        *out_event = event;
    }
    1
}

#[no_mangle]
pub extern "C" fn nort_liquid_events_is_shortcut_key(
    key: c_int,
    control: c_int,
    shift: c_int,
    alt: c_int,
) -> c_int {
    let mods = KeyModifiers {
        shift,
        control,
        alt,
        meta: 0,
    };
    let result = match (key, mods.control, mods.shift, mods.alt) {
        (VK_T, 1, 0, 0) => 1,
        (VK_T, 1, 1, 0) => 2,
        (VK_W, 1, 0, 0) => 3,
        (VK_L, 1, 0, 0) => 4,
        (VK_J, 1, 0, 0) => 5,
        (VK_K, 1, 0, 0) => 6,
        (VK_N, 1, 0, 0) => 7,
        (VK_O, 1, 0, 0) => 8,
        (VK_P, 1, 0, 0) => 9,
        (VK_S, 1, 0, 0) => 10,
        (VK_F, 1, 0, 0) => 11,
        (VK_R, 1, 0, 0) => 12,
        (VK_TAB, 1, 0, 0) => 13,
        (VK_TAB, 1, 1, 0) => 14,
        (VK_F4, 1, 0, 0) => 15,
        (VK_F4, 0, 0, 1) => 16,
        (VK_ESCAPE, 0, 0, 0) => 17,
        (VK_F11, 0, 0, 0) => 18,
        (VK_F12, 0, 0, 0) => 19,
        _ => return 0,
    };
    result
}

fn current_time_ms() -> u64 {
    use std::time::{SystemTime, UNIX_EPOCH};
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .unwrap_or_default()
        .as_millis() as u64
}
