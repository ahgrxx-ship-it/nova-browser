// Liquid design tokens and layout helpers for NORT.
// Exposed via FFI to C++.
// Component library: LiquidSurface, LiquidPanel, LiquidFlyout, LiquidIsland,
// LiquidButton, LiquidIconButton, LiquidInput, LiquidSearch, LiquidToggle,
// LiquidSlider, LiquidList, LiquidSeparator, LiquidTooltip, LiquidDialog,
// LiquidTab, LiquidSidebar, LiquidScrollBar, LiquidContextMenu.

use std::os::raw::{c_float, c_int};

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct ColorF {
    pub r: c_float,
    pub g: c_float,
    pub b: c_float,
    pub a: c_float,
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct SurfaceStyleFFI {
    pub top: ColorF,
    pub bottom: ColorF,
    pub border: ColorF,
    pub sheen: ColorF,
    pub radius: c_float,
    pub border_width: c_float,
    pub inner_highlight: c_int,
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct RectF {
    pub left: c_float,
    pub top: c_float,
    pub right: c_float,
    pub bottom: c_float,
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct SizeF {
    pub width: c_float,
    pub height: c_float,
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct PointF {
    pub x: c_float,
    pub y: c_float,
}

// Theme enum
#[repr(C)]
#[derive(Debug, Copy, Clone, PartialEq)]
pub enum LiquidTheme {
    LiquidSignature = 0, // Cristal oscuro y profundidad
    Obsidian = 1,        // Negro sólido y minimalismo
    Silver = 2,          // Tema claro monocromático
    Lite = 3,            // Efectos reducidos, máximo ahorro
}

impl LiquidTheme {
    fn palette(&self) -> Palette {
        match self {
            LiquidTheme::LiquidSignature => Palette {
                obsidian: ColorF { r: 0.035, g: 0.035, b: 0.043, a: 1.0 },
                carbon: ColorF { r: 0.067, g: 0.067, b: 0.075, a: 1.0 },
                graphite: ColorF { r: 0.106, g: 0.106, b: 0.118, a: 1.0 },
                smoke: ColorF { r: 0.188, g: 0.188, b: 0.204, a: 1.0 },
                silver: ColorF { r: 0.839, g: 0.839, b: 0.847, a: 1.0 },
                text: ColorF { r: 0.961, g: 0.961, b: 0.961, a: 1.0 },
                muted: ColorF { r: 0.655, g: 0.655, b: 0.671, a: 1.0 },
                border: ColorF { r: 1.0, g: 1.0, b: 1.0, a: 0.07 },
                surface_glass: true,
            },
            LiquidTheme::Obsidian => Palette {
                obsidian: ColorF { r: 0.02, g: 0.02, b: 0.02, a: 1.0 },
                carbon: ColorF { r: 0.05, g: 0.05, b: 0.05, a: 1.0 },
                graphite: ColorF { r: 0.08, g: 0.08, b: 0.08, a: 1.0 },
                smoke: ColorF { r: 0.12, g: 0.12, b: 0.12, a: 1.0 },
                silver: ColorF { r: 0.7, g: 0.7, b: 0.7, a: 1.0 },
                text: ColorF { r: 0.95, g: 0.95, b: 0.95, a: 1.0 },
                muted: ColorF { r: 0.55, g: 0.55, b: 0.55, a: 1.0 },
                border: ColorF { r: 1.0, g: 1.0, b: 1.0, a: 0.05 },
                surface_glass: false,
            },
            LiquidTheme::Silver => Palette {
                obsidian: ColorF { r: 0.98, g: 0.98, b: 0.98, a: 1.0 },
                carbon: ColorF { r: 0.94, g: 0.94, b: 0.94, a: 1.0 },
                graphite: ColorF { r: 0.88, g: 0.88, b: 0.88, a: 1.0 },
                smoke: ColorF { r: 0.82, g: 0.82, b: 0.82, a: 1.0 },
                silver: ColorF { r: 0.7, g: 0.7, b: 0.7, a: 1.0 },
                text: ColorF { r: 0.1, g: 0.1, b: 0.1, a: 1.0 },
                muted: ColorF { r: 0.4, g: 0.4, b: 0.4, a: 1.0 },
                border: ColorF { r: 0.0, g: 0.0, b: 0.0, a: 0.1 },
                surface_glass: false,
            },
            LiquidTheme::Lite => Palette {
                obsidian: ColorF { r: 0.035, g: 0.035, b: 0.043, a: 1.0 },
                carbon: ColorF { r: 0.067, g: 0.067, b: 0.075, a: 1.0 },
                graphite: ColorF { r: 0.106, g: 0.106, b: 0.118, a: 1.0 },
                smoke: ColorF { r: 0.188, g: 0.188, b: 0.204, a: 1.0 },
                silver: ColorF { r: 0.839, g: 0.839, b: 0.847, a: 1.0 },
                text: ColorF { r: 0.961, g: 0.961, b: 0.961, a: 1.0 },
                muted: ColorF { r: 0.655, g: 0.655, b: 0.671, a: 1.0 },
                border: ColorF { r: 1.0, g: 1.0, b: 1.0, a: 0.07 },
                surface_glass: false,
            },
        }
    }
}

#[derive(Debug, Copy, Clone)]
struct Palette {
    obsidian: ColorF,
    carbon: ColorF,
    graphite: ColorF,
    smoke: ColorF,
    silver: ColorF,
    text: ColorF,
    muted: ColorF,
    border: ColorF,
    surface_glass: bool,
}

// Surface styles for each theme
#[no_mangle]
pub extern "C" fn nort_liquid_surface_for_theme(theme: LiquidTheme, kind: c_int, radius: c_float) -> SurfaceStyleFFI {
    let palette = theme.palette();
    let glass = palette.surface_glass;
    match kind {
        0 => { // Crystal
            SurfaceStyleFFI {
                top: if glass { palette.graphite } else { palette.carbon },
                bottom: if glass { palette.obsidian } else { palette.obsidian },
                border: palette.border,
                sheen: if glass { ColorF { r: 1.0, g: 1.0, b: 1.0, a: 0.08 } } else { ColorF { r: 0.0, g: 0.0, b: 0.0, a: 0.0 } },
                radius,
                border_width: 1.0,
                inner_highlight: if glass { 1 } else { 0 },
            }
        }
        1 => { // Inset
            SurfaceStyleFFI {
                top: palette.carbon,
                bottom: palette.obsidian,
                border: ColorF { r: 1.0, g: 1.0, b: 1.0, a: 0.05 },
                sheen: ColorF { r: 0.0, g: 0.0, b: 0.0, a: 0.0 },
                radius,
                border_width: 1.0,
                inner_highlight: 0,
            }
        }
        2 => { // Accent
            SurfaceStyleFFI {
                top: palette.silver,
                bottom: palette.silver,
                border: ColorF { r: palette.silver.r, g: palette.silver.g, b: palette.silver.b, a: 0.45 },
                sheen: ColorF { r: 1.0, g: 1.0, b: 1.0, a: 0.16 },
                radius,
                border_width: 1.0,
                inner_highlight: 1,
            }
        }
        3 => { // Panel
            SurfaceStyleFFI {
                top: if glass { palette.carbon } else { palette.carbon },
                bottom: if glass { palette.obsidian } else { palette.obsidian },
                border: ColorF { r: 1.0, g: 1.0, b: 1.0, a: 0.09 },
                sheen: if glass { ColorF { r: 1.0, g: 1.0, b: 1.0, a: 0.05 } } else { ColorF { r: 0.0, g: 0.0, b: 0.0, a: 0.0 } },
                radius,
                border_width: 1.0,
                inner_highlight: if glass { 1 } else { 0 },
            }
        }
        4 => { // Flyout/Menu
            SurfaceStyleFFI {
                top: if glass { palette.graphite } else { palette.carbon },
                bottom: if glass { palette.obsidian } else { palette.obsidian },
                border: palette.border,
                sheen: if glass { ColorF { r: 1.0, g: 1.0, b: 1.0, a: 0.06 } } else { ColorF { r: 0.0, g: 0.0, b: 0.0, a: 0.0 } },
                radius,
                border_width: 1.0,
                inner_highlight: if glass { 1 } else { 0 },
            }
        }
        _ => SurfaceStyleFFI {
            top: palette.obsidian,
            bottom: palette.obsidian,
            border: palette.border,
            sheen: ColorF { r: 0.0, g: 0.0, b: 0.0, a: 0.0 },
            radius,
            border_width: 1.0,
            inner_highlight: 0,
        },
    }
}

// Backward compat
#[no_mangle]
pub extern "C" fn nort_liquid_crystal_surface(radius: c_float) -> SurfaceStyleFFI {
    nort_liquid_surface_for_theme(LiquidTheme::LiquidSignature, 0, radius)
}
#[no_mangle]
pub extern "C" fn nort_liquid_inset_surface(radius: c_float) -> SurfaceStyleFFI {
    nort_liquid_surface_for_theme(LiquidTheme::LiquidSignature, 1, radius)
}
#[no_mangle]
pub extern "C" fn nort_liquid_accent_surface(radius: c_float) -> SurfaceStyleFFI {
    nort_liquid_surface_for_theme(LiquidTheme::LiquidSignature, 2, radius)
}
#[no_mangle]
pub extern "C" fn nort_liquid_panel_surface(radius: c_float) -> SurfaceStyleFFI {
    nort_liquid_surface_for_theme(LiquidTheme::LiquidSignature, 3, radius)
}
#[no_mangle]
pub extern "C" fn nort_liquid_flyout_surface(radius: c_float) -> SurfaceStyleFFI {
    nort_liquid_surface_for_theme(LiquidTheme::LiquidSignature, 4, radius)
}

// Layout helpers
#[no_mangle]
pub extern "C" fn nort_liquid_rounded_rect(bounds: RectF, _radius: c_float, inset: c_float, out: *mut RectF) {
    unsafe {
        *out = RectF {
            left: bounds.left + inset,
            top: bounds.top + inset,
            right: bounds.right - inset,
            bottom: bounds.bottom - inset,
        };
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_rect_inset(rect: RectF, inset: c_float, out: *mut RectF) {
    unsafe {
        *out = RectF {
            left: rect.left + inset,
            top: rect.top + inset,
            right: rect.right - inset,
            bottom: rect.bottom - inset,
        };
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_rect_center(outer: RectF, inner_size: SizeF, out: *mut RectF) {
    unsafe {
        let cx = (outer.left + outer.right) * 0.5;
        let cy = (outer.top + outer.bottom) * 0.5;
        *out = RectF {
            left: cx - inner_size.width * 0.5,
            top: cy - inner_size.height * 0.5,
            right: cx + inner_size.width * 0.5,
            bottom: cy + inner_size.height * 0.5,
        };
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_island_size(items: c_int, item_width: c_float, gap: c_float, padding: c_float, out: *mut SizeF) {
    unsafe {
        let count = items as f32;
        *out = SizeF {
            width: count * item_width + (count - 1.0).max(0.0) * gap + 2.0 * padding,
            height: 36.0 + 2.0 * padding,
        };
    }
}

// Animation timing
#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct AnimTiming {
    pub hover_ms: c_int,
    pub press_ms: c_int,
    pub open_ms: c_int,
    pub close_ms: c_int,
    pub transition_ms: c_int,
}

#[no_mangle]
pub extern "C" fn nort_liquid_anim_timing(reduced_motion: c_int, out: *mut AnimTiming) {
    unsafe {
        if reduced_motion != 0 {
            *out = AnimTiming { hover_ms: 0, press_ms: 0, open_ms: 0, close_ms: 0, transition_ms: 0 };
        } else {
            *out = AnimTiming { hover_ms: 80, press_ms: 50, open_ms: 150, close_ms: 120, transition_ms: 200 };
        }
    }
}

// GlassFlyout anchor and positioning
#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct FlyoutParams {
    pub anchor_x: c_float,
    pub anchor_y: c_float,
    pub anchor_w: c_float,
    pub anchor_h: c_float,
    pub content_w: c_float,
    pub content_h: c_float,
    pub viewport_w: c_float,
    pub viewport_h: c_float,
    pub prefer_below: c_int,
    pub prefer_right: c_int,
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct FlyoutPosition {
    pub x: c_float,
    pub y: c_float,
    pub flip_x: c_int,
    pub flip_y: c_int,
}

#[no_mangle]
pub extern "C" fn nort_liquid_flyout_position(params: FlyoutParams, out: *mut FlyoutPosition) {
    unsafe {
        let mut x = params.anchor_x;
        let mut y = params.anchor_y + params.anchor_h + 4.0; // below by default
        let mut flip_y = 0;
        let mut flip_x = 0;

        // Check if fits below
        if y + params.content_h > params.viewport_h - 8.0 {
            // Try above
            y = params.anchor_y - params.content_h - 4.0;
            flip_y = 1;
            if y < 8.0 {
                // Clamp to viewport
                y = 8.0;
                flip_y = 0;
            }
        }

        // Horizontal
        if params.prefer_right != 0 {
            x = params.anchor_x + params.anchor_w - params.content_w;
        } else {
            x = params.anchor_x;
        }

        // Check horizontal bounds
        if x < 8.0 {
            x = 8.0;
        } else if x + params.content_w > params.viewport_w - 8.0 {
            x = params.viewport_w - params.content_w - 8.0;
            flip_x = 1;
        }

        *out = FlyoutPosition { x, y, flip_x, flip_y };
    }
}

// Theme getter/setter
static mut CURRENT_THEME: LiquidTheme = LiquidTheme::LiquidSignature;

#[no_mangle]
pub extern "C" fn nort_liquid_get_theme() -> LiquidTheme {
    unsafe { CURRENT_THEME }
}

#[no_mangle]
pub extern "C" fn nort_liquid_set_theme(theme: LiquidTheme) {
    unsafe { CURRENT_THEME = theme; }
}