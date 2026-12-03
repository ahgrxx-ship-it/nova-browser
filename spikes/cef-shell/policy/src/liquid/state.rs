// Liquid visual state management.
// Component states, transitions, and persistence.

use crate::liquid::{
    c_float, c_int, ComponentKind, ComponentMetrics, ComponentRect, ComponentState, LiquidTheme,
    PointF, RectF, SizeF,
};
use std::collections::HashMap;

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct VisualState {
    pub theme: LiquidTheme,
    pub dpi: c_int,
    pub scale: c_float,
    pub reduced_motion: c_int,
    pub high_contrast: c_int,
}

impl Default for VisualState {
    fn default() -> Self {
        Self {
            theme: LiquidTheme::LiquidSignature,
            dpi: 96,
            scale: 1.0,
            reduced_motion: 0,
            high_contrast: 0,
        }
    }
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct ComponentInstance {
    pub id: u64,
    pub kind: ComponentKind,
    pub bounds: RectF,
    pub state: ComponentState,
    pub theme: LiquidTheme,
    pub metrics: ComponentMetrics,
    pub z_index: c_int,
    pub visible: c_int,
    pub parent: u64,
    pub children: [u64; 8],
    pub child_count: c_int,
}

impl ComponentInstance {
    pub fn new(id: u64, kind: ComponentKind, bounds: RectF, theme: LiquidTheme) -> Self {
        let metrics = kind.default_metrics();
        Self {
            id,
            kind,
            bounds,
            state: ComponentState::default(),
            theme,
            metrics,
            z_index: 0,
            visible: 1,
            parent: 0,
            children: [0; 8],
            child_count: 0,
        }
    }

    pub fn hit_test(&self, point: crate::liquid::PointF) -> bool {
        point.x >= self.bounds.left
            && point.x < self.bounds.right
            && point.y >= self.bounds.top
            && point.y < self.bounds.bottom
    }

    pub fn set_hover(&mut self, hover: bool) {
        self.state.hovered = if hover { 1 } else { 0 };
    }

    pub fn set_pressed(&mut self, pressed: bool) {
        self.state.pressed = if pressed { 1 } else { 0 };
    }

    pub fn set_focused(&mut self, focused: bool) {
        self.state.focused = if focused { 1 } else { 0 };
    }

    pub fn set_selected(&mut self, selected: bool) {
        self.state.selected = if selected { 1 } else { 0 };
    }

    pub fn set_disabled(&mut self, disabled: bool) {
        self.state.disabled = if disabled { 1 } else { 0 };
    }

    pub fn set_anim_progress(&mut self, progress: f32) {
        self.state.anim_progress = progress.clamp(0.0, 1.0);
    }
}

struct StateRegistry {
    components: HashMap<u64, ComponentInstance>,
    next_id: u64,
    root_id: u64,
    focus_id: u64,
    hover_id: u64,
    capture_id: u64,
}

static STATE_REGISTRY: std::sync::OnceLock<std::sync::Mutex<StateRegistry>> =
    std::sync::OnceLock::new();

fn get_registry() -> &'static std::sync::Mutex<StateRegistry> {
    STATE_REGISTRY.get_or_init(|| {
        std::sync::Mutex::new(StateRegistry {
            components: HashMap::new(),
            next_id: 1,
            root_id: 0,
            focus_id: 0,
            hover_id: 0,
            capture_id: 0,
        })
    })
}

/// Hard bound on the component registry (create/destroy are paired, but a
/// misbehaving native caller must not grow the map without limit). `0` is an
/// invalid id (`root_id = 0`), so callers get a clean failure sentinel.
const MAX_LIQUID_COMPONENTS: usize = 4096;

#[no_mangle]
pub extern "C" fn nort_liquid_state_create_component(
    kind: crate::liquid::ComponentKind,
    bounds: crate::liquid::RectF,
    theme: crate::liquid::LiquidTheme,
) -> u64 {
    let mut registry = get_registry().lock().unwrap();
    if registry.components.len() >= MAX_LIQUID_COMPONENTS {
        return 0;
    }
    let id = registry.next_id;
    registry.next_id += 1;

    let component = ComponentInstance::new(id, kind, bounds, theme);
    registry.components.insert(id, component);

    id
}

#[no_mangle]
pub extern "C" fn nort_liquid_state_destroy_component(id: u64) -> c_int {
    let mut registry = get_registry().lock().unwrap();
    if registry.components.remove(&id).is_some() {
        1
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_state_get_component(id: u64, out: *mut ComponentInstance) -> c_int {
    let registry = get_registry().lock().unwrap();
    if let Some(comp) = registry.components.get(&id) {
        unsafe {
            *out = comp.clone();
        }
        1
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_state_update_component(
    id: u64,
    bounds: crate::liquid::RectF,
    state: ComponentState,
) -> c_int {
    let mut registry = get_registry().lock().unwrap();
    if let Some(comp) = registry.components.get_mut(&id) {
        comp.bounds = bounds;
        comp.state = state;
        1
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_state_set_hover(id: u64, hover: c_int) -> c_int {
    let mut registry = get_registry().lock().unwrap();
    if let Some(comp) = registry.components.get_mut(&id) {
        comp.set_hover(hover != 0);
        if hover != 0 {
            registry.hover_id = id;
        }
        1
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_state_set_pressed(id: u64, pressed: c_int) -> c_int {
    let mut registry = get_registry().lock().unwrap();
    if let Some(comp) = registry.components.get_mut(&id) {
        comp.set_pressed(pressed != 0);
        if pressed != 0 {
            registry.capture_id = id;
        }
        1
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_state_set_focus(id: u64, focus: c_int) -> c_int {
    let mut registry = get_registry().lock().unwrap();
    if let Some(comp) = registry.components.get_mut(&id) {
        comp.set_focused(focus != 0);
        if focus != 0 {
            registry.focus_id = id;
        }
        1
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_state_set_selected(id: u64, selected: c_int) -> c_int {
    let mut registry = get_registry().lock().unwrap();
    if let Some(comp) = registry.components.get_mut(&id) {
        comp.set_selected(selected != 0);
        1
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_state_set_anim_progress(id: u64, progress: c_float) -> c_int {
    let mut registry = get_registry().lock().unwrap();
    if let Some(comp) = registry.components.get_mut(&id) {
        comp.set_anim_progress(progress);
        1
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_state_set_bounds(id: u64, bounds: crate::liquid::RectF) -> c_int {
    let mut registry = get_registry().lock().unwrap();
    if let Some(comp) = registry.components.get_mut(&id) {
        comp.bounds = bounds;
        1
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_state_hit_test(x: c_float, y: c_float) -> u64 {
    let registry = get_registry().lock().unwrap();
    let point = crate::liquid::PointF { x, y };

    // Check in reverse z-order (topmost first)
    let mut components: Vec<_> = registry.components.values().collect();
    components.sort_by(|a, b| b.z_index.cmp(&a.z_index));

    for comp in components {
        if comp.visible != 0 && comp.hit_test(point) {
            return comp.id;
        }
    }
    0
}

#[no_mangle]
pub extern "C" fn nort_liquid_state_get_focus() -> u64 {
    get_registry().lock().unwrap().focus_id
}

#[no_mangle]
pub extern "C" fn nort_liquid_state_get_hover() -> u64 {
    get_registry().lock().unwrap().hover_id
}

#[no_mangle]
pub extern "C" fn nort_liquid_state_set_theme(theme: crate::liquid::LiquidTheme) -> c_int {
    let mut registry = get_registry().lock().unwrap();
    for comp in registry.components.values_mut() {
        comp.theme = theme;
    }
    1
}

#[no_mangle]
pub extern "C" fn nort_liquid_state_get_component_count() -> c_int {
    get_registry().lock().unwrap().components.len() as c_int
}
