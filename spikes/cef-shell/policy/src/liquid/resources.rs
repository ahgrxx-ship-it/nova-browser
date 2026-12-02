// Liquid resource management.
// COM resource caching, geometry caching, device loss recovery.

use crate::liquid::{c_float, c_int, ColorF, RectF, SizeF};
use std::collections::HashMap;
use std::sync::{Mutex, OnceLock};

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct BrushKey {
    pub color: ColorF,
    pub kind: c_int, // 0=solid, 1=linear_gradient, 2=radial_gradient
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct GradientKey {
    pub stops: [ColorF; 4],
    pub stop_count: c_int,
    pub angle: c_float,
}

impl PartialEq for BrushKey {
    fn eq(&self, other: &Self) -> bool {
        self.color == other.color && self.kind == other.kind
    }
}

impl Eq for BrushKey {}

impl std::hash::Hash for BrushKey {
    fn hash<H: std::hash::Hasher>(&self, state: &mut H) {
        (
            self.color.r.to_bits(),
            self.color.g.to_bits(),
            self.color.b.to_bits(),
            self.color.a.to_bits(),
            self.kind,
        )
            .hash(state);
    }
}

impl PartialEq for GradientKey {
    fn eq(&self, other: &Self) -> bool {
        self.angle == other.angle
            && self.stop_count == other.stop_count
            && self
                .stops
                .iter()
                .zip(other.stops.iter())
                .all(|(a, b)| a == b)
    }
}

impl Eq for GradientKey {}

impl std::hash::Hash for GradientKey {
    fn hash<H: std::hash::Hasher>(&self, state: &mut H) {
        self.angle.to_bits().hash(state);
        self.stop_count.hash(state);
        for stop in &self.stops {
            (
                stop.r.to_bits(),
                stop.g.to_bits(),
                stop.b.to_bits(),
                stop.a.to_bits(),
            )
                .hash(state);
        }
    }
}

// Geometry cache key
#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct GeometryKey {
    pub kind: c_int, // 0=rounded_rect, 1=ellipse, 2=path
    pub rect: RectF,
    pub radius: c_float,
    pub dpi: c_int,
}

impl PartialEq for GeometryKey {
    fn eq(&self, other: &Self) -> bool {
        self.kind == other.kind
            && self.rect == other.rect
            && self.radius == other.radius
            && self.dpi == other.dpi
    }
}

impl Eq for GeometryKey {}

impl std::hash::Hash for GeometryKey {
    fn hash<H: std::hash::Hasher>(&self, state: &mut H) {
        self.kind.hash(state);
        // RectF has f32 fields which don't implement Hash, so we use to_bits
        (
            self.rect.left.to_bits(),
            self.rect.top.to_bits(),
            self.rect.right.to_bits(),
            self.rect.bottom.to_bits(),
        )
            .hash(state);
        self.radius.to_bits().hash(state);
        self.dpi.hash(state);
    }
}

// Thread-local resource caches
static BRUSH_CACHE: OnceLock<Mutex<HashMap<BrushKey, usize>>> = OnceLock::new();
static GRADIENT_CACHE: OnceLock<Mutex<HashMap<GradientKey, usize>>> = OnceLock::new();
static GEOMETRY_CACHE: OnceLock<Mutex<HashMap<GeometryKey, usize>>> = OnceLock::new();

#[no_mangle]
pub extern "C" fn nort_liquid_resource_get_brush_cache_size() -> c_int {
    BRUSH_CACHE
        .get_or_init(|| Mutex::new(HashMap::new()))
        .lock()
        .unwrap()
        .len() as c_int
}

#[no_mangle]
pub extern "C" fn nort_liquid_resource_get_gradient_cache_size() -> c_int {
    GRADIENT_CACHE
        .get_or_init(|| Mutex::new(HashMap::new()))
        .lock()
        .unwrap()
        .len() as c_int
}

#[no_mangle]
pub extern "C" fn nort_liquid_resource_get_geometry_cache_size() -> c_int {
    GEOMETRY_CACHE
        .get_or_init(|| Mutex::new(HashMap::new()))
        .lock()
        .unwrap()
        .len() as c_int
}

#[no_mangle]
pub extern "C" fn nort_liquid_resource_clear_caches() {
    if let Some(cache) = BRUSH_CACHE.get() {
        cache.lock().unwrap().clear();
    }
    if let Some(cache) = GRADIENT_CACHE.get() {
        cache.lock().unwrap().clear();
    }
    if let Some(cache) = GEOMETRY_CACHE.get() {
        cache.lock().unwrap().clear();
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_resource_trim_caches(max_entries: c_int) {
    if let Some(cache) = BRUSH_CACHE.get() {
        let mut guard = cache.lock().unwrap();
        while guard.len() > max_entries as usize {
            if let Some(key) = guard.keys().next().cloned() {
                guard.remove(&key);
            } else {
                break;
            }
        }
    }
    if let Some(cache) = GRADIENT_CACHE.get() {
        let mut guard = cache.lock().unwrap();
        while guard.len() > max_entries as usize {
            if let Some(key) = guard.keys().next().cloned() {
                guard.remove(&key);
            } else {
                break;
            }
        }
    }
    if let Some(cache) = GEOMETRY_CACHE.get() {
        let mut guard = cache.lock().unwrap();
        while guard.len() > max_entries as usize {
            if let Some(key) = guard.keys().next().cloned() {
                guard.remove(&key);
            } else {
                break;
            }
        }
    }
}

// Device loss notification
#[no_mangle]
pub extern "C" fn nort_liquid_resource_on_device_lost() {
    // Clear all caches when device is lost
    nort_liquid_resource_clear_caches();
}

#[no_mangle]
pub extern "C" fn nort_liquid_resource_on_device_reset() {
    // Caches will be rebuilt lazily
}
