// Liquid invalidation system.
// Event-driven rendering, partial invalidation, dirty region tracking.

use crate::liquid::{c_float, c_int, RectF};
use std::collections::VecDeque;

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct DirtyRect {
    pub bounds: RectF,
    pub priority: c_int, // 0=low, 1=normal, 2=high
    pub timestamp: u64,
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct InvalidationConfig {
    pub coalesce_threshold_ms: c_int,
    pub max_dirty_rects: c_int,
    pub coalesce_distance: c_float,
}

impl Default for InvalidationConfig {
    fn default() -> Self {
        Self {
            coalesce_threshold_ms: 16, // ~60fps
            max_dirty_rects: 64,
            coalesce_distance: 4.0,
        }
    }
}

struct InvalidationState {
    dirty_rects: VecDeque<DirtyRect>,
    last_flush: u64,
    config: InvalidationConfig,
    frame_callback: Option<extern "C" fn()>,
}

static INVALIDATION: std::sync::OnceLock<std::sync::Mutex<InvalidationState>> =
    std::sync::OnceLock::new();

fn get_state() -> &'static std::sync::Mutex<InvalidationState> {
    INVALIDATION.get_or_init(|| {
        std::sync::Mutex::new(InvalidationState {
            dirty_rects: VecDeque::new(),
            last_flush: 0,
            config: InvalidationConfig::default(),
            frame_callback: None,
        })
    })
}

#[no_mangle]
pub extern "C" fn nort_liquid_invalidate_rect(bounds: RectF, priority: c_int) {
    let now = current_time_ms();
    let mut state = get_state().lock().unwrap();

    let rect = DirtyRect {
        bounds,
        priority,
        timestamp: now,
    };

    // Coalesce with existing rects if close
    let coalesce_distance = state.config.coalesce_distance;
    if coalesce_distance > 0.0 {
        let mut merged = false;
        for existing in state.dirty_rects.iter_mut() {
            if rects_overlap_or_close(&existing.bounds, &rect.bounds, coalesce_distance) {
                existing.bounds = union_rect(&existing.bounds, &rect.bounds);
                existing.priority = existing.priority.max(rect.priority);
                existing.timestamp = now;
                merged = true;
                break;
            }
        }
        if !merged {
            state.dirty_rects.push_back(rect);
        }
    } else {
        state.dirty_rects.push_back(rect);
    }

    // Enforce max rects
    let max_dirty = state.config.max_dirty_rects;
    while state.dirty_rects.len() > max_dirty as usize {
        state.dirty_rects.pop_front();
    }

    // Schedule flush if needed
    let threshold = state.config.coalesce_threshold_ms;
    if state.frame_callback.is_some() && now - state.last_flush >= threshold as u64 {
        (state.frame_callback.unwrap())();
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_invalidate_set_config(config: InvalidationConfig) {
    let mut state = get_state().lock().unwrap();
    state.config = config;
}

#[no_mangle]
pub extern "C" fn nort_liquid_invalidate_set_frame_callback(callback: extern "C" fn()) {
    let mut state = get_state().lock().unwrap();
    state.frame_callback = Some(callback);
}

#[no_mangle]
pub extern "C" fn nort_liquid_invalidate_flush(
    out_rects: *mut crate::liquid::RectF,
    max_rects: c_int,
) -> c_int {
    let mut state = get_state().lock().unwrap();
    let count = state.dirty_rects.len().min(max_rects as usize);

    let out_slice = unsafe { std::slice::from_raw_parts_mut(out_rects, max_rects as usize) };
    for i in 0..count {
        if let Some(rect) = state.dirty_rects.pop_front() {
            out_slice[i] = rect.bounds;
        }
    }

    state.last_flush = current_time_ms();
    count as c_int
}

#[no_mangle]
pub extern "C" fn nort_liquid_invalidate_pending_count() -> c_int {
    get_state().lock().unwrap().dirty_rects.len() as c_int
}

#[no_mangle]
pub extern "C" fn nort_liquid_invalidate_clear() {
    get_state().lock().unwrap().dirty_rects.clear();
}

fn current_time_ms() -> u64 {
    use std::time::{SystemTime, UNIX_EPOCH};
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .unwrap_or_default()
        .as_millis() as u64
}

fn rects_overlap_or_close(
    a: &crate::liquid::RectF,
    b: &crate::liquid::RectF,
    distance: f32,
) -> bool {
    let expanded_a = crate::liquid::RectF {
        left: a.left - distance,
        top: a.top - distance,
        right: a.right + distance,
        bottom: a.bottom + distance,
    };

    !(expanded_a.right < b.left
        || expanded_a.left > b.right
        || expanded_a.bottom < b.top
        || expanded_a.top > b.bottom)
}

fn union_rect(a: &crate::liquid::RectF, b: &crate::liquid::RectF) -> crate::liquid::RectF {
    crate::liquid::RectF {
        left: a.left.min(b.left),
        top: a.top.min(b.top),
        right: a.right.max(b.right),
        bottom: a.bottom.max(b.bottom),
    }
}
