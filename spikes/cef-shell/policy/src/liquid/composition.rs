// Liquid Windows Composition integration.
// DirectComposition, DWM, and system backdrop management - stub for compilation.

use crate::liquid::{c_int, LiquidTheme};

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct CompositionTarget {
    pub hwnd: isize,
    pub visual: isize,
    pub surface: isize,
    pub dpi: c_int,
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct BackdropConfig {
    pub enable_mica: c_int,
    pub enable_acrylic: c_int,
    pub fallback_color: u32,
    pub corner_radius: c_int,
}

impl Default for BackdropConfig {
    fn default() -> Self {
        Self {
            enable_mica: 1,
            enable_acrylic: 1,
            fallback_color: 0xFF09090B,
            corner_radius: 12,
        }
    }
}

// Apply system backdrop (Mica/Acrylic) to window - stub
#[no_mangle]
pub extern "C" fn nort_liquid_composition_apply_backdrop(
    _hwnd: isize,
    _config: BackdropConfig,
) -> c_int {
    0
}

// Remove backdrop (fallback to solid)
#[no_mangle]
pub extern "C" fn nort_liquid_composition_remove_backdrop(_hwnd: isize) -> c_int {
    0
}

// Check composition availability
#[no_mangle]
pub extern "C" fn nort_liquid_composition_available() -> c_int {
    0
}

// Create composition visual for a window
#[no_mangle]
pub extern "C" fn nort_liquid_composition_create_visual(
    _hwnd: isize,
    _out_visual: *mut isize,
) -> c_int {
    0
}

// Apply theme to composition visual
#[no_mangle]
pub extern "C" fn nort_liquid_composition_apply_theme(
    _visual: isize,
    _theme: crate::liquid::LiquidTheme,
) -> c_int {
    0
}

// Enable/disable composition effects for performance
#[no_mangle]
pub extern "C" fn nort_liquid_composition_set_performance_mode(_enabled: c_int) {}

// Get current composition capabilities
#[no_mangle]
pub extern "C" fn nort_liquid_composition_capabilities(
    out_supports_mica: *mut c_int,
    out_supports_acrylic: *mut c_int,
    out_supports_dwm: *mut c_int,
) {
    unsafe {
        *out_supports_mica = 0;
        *out_supports_acrylic = 0;
        *out_supports_dwm = 0;
    }
}
