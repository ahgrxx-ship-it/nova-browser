// Liquid design tokens and layout helpers for NORT.
// Exposed via FFI to C++.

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

#[no_mangle]
pub extern "C" fn nort_liquid_crystal_surface(radius: c_float) -> SurfaceStyleFFI {
    SurfaceStyleFFI {
        top: ColorF {
            r: 0.10,
            g: 0.10,
            b: 0.10,
            a: 0.95,
        },
        bottom: ColorF {
            r: 0.03,
            g: 0.03,
            b: 0.03,
            a: 0.98,
        },
        border: ColorF {
            r: 1.0,
            g: 1.0,
            b: 1.0,
            a: 0.08,
        },
        sheen: ColorF {
            r: 1.0,
            g: 1.0,
            b: 1.0,
            a: 0.04,
        },
        radius,
        border_width: 1.0,
        inner_highlight: 1,
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_inset_surface(radius: c_float) -> SurfaceStyleFFI {
    SurfaceStyleFFI {
        top: ColorF {
            r: 0.12,
            g: 0.12,
            b: 0.12,
            a: 0.90,
        },
        bottom: ColorF {
            r: 0.05,
            g: 0.05,
            b: 0.05,
            a: 0.95,
        },
        border: ColorF {
            r: 1.0,
            g: 1.0,
            b: 1.0,
            a: 0.05,
        },
        sheen: ColorF {
            r: 0.0,
            g: 0.0,
            b: 0.0,
            a: 0.0,
        },
        radius,
        border_width: 1.0,
        inner_highlight: 0,
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_accent_surface(radius: c_float) -> SurfaceStyleFFI {
    SurfaceStyleFFI {
        top: ColorF {
            r: 0.18,
            g: 0.30,
            b: 0.50,
            a: 0.22,
        },
        bottom: ColorF {
            r: 0.18,
            g: 0.30,
            b: 0.50,
            a: 0.38,
        },
        border: ColorF {
            r: 0.18,
            g: 0.30,
            b: 0.50,
            a: 0.55,
        },
        sheen: ColorF {
            r: 1.0,
            g: 1.0,
            b: 1.0,
            a: 0.16,
        },
        radius,
        border_width: 1.0,
        inner_highlight: 1,
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_panel_surface(radius: c_float) -> SurfaceStyleFFI {
    SurfaceStyleFFI {
        top: ColorF {
            r: 0.10,
            g: 0.10,
            b: 0.10,
            a: 0.96,
        },
        bottom: ColorF {
            r: 0.05,
            g: 0.05,
            b: 0.05,
            a: 0.97,
        },
        border: ColorF {
            r: 1.0,
            g: 1.0,
            b: 1.0,
            a: 0.09,
        },
        sheen: ColorF {
            r: 1.0,
            g: 1.0,
            b: 1.0,
            a: 0.05,
        },
        radius,
        border_width: 1.0,
        inner_highlight: 1,
    }
}

// Simple layout helper: compute inset rect for rounded rectangle.
#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct RectF {
    pub left: c_float,
    pub top: c_float,
    pub right: c_float,
    pub bottom: c_float,
}

#[no_mangle]
pub extern "C" fn nort_liquid_rounded_rect(
    bounds: RectF,
    _radius: c_float,
    inset: c_float,
    out: *mut RectF,
) {
    unsafe {
        *out = RectF {
            left: bounds.left + inset,
            top: bounds.top + inset,
            right: bounds.right - inset,
            bottom: bounds.bottom - inset,
        };
    }
}
