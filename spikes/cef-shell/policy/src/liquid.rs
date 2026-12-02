// Liquid - NORT Browser's native UI engine.
// Modular design: theme, palette, geometry, layout, state, events, resources,
// materials, components, animation, accessibility, invalidation, composition.

use std::os::raw::{c_int, c_float};

#[repr(C)]
#[derive(Debug, Copy, Clone, PartialEq)]
pub struct ColorF {
    pub r: c_float,
    pub g: c_float,
    pub b: c_float,
    pub a: c_float,
}

#[repr(C)]
#[derive(Debug, Copy, Clone, PartialEq)]
pub struct RectF {
    pub left: c_float,
    pub top: c_float,
    pub right: c_float,
    pub bottom: c_float,
}

#[repr(C)]
#[derive(Debug, Copy, Clone, PartialEq)]
pub struct SizeF {
    pub width: c_float,
    pub height: c_float,
}

#[repr(C)]
#[derive(Debug, Copy, Clone, PartialEq)]
pub struct PointF {
    pub x: c_float,
    pub y: c_float,
}

#[repr(C)]
#[derive(Debug, Copy, Clone, PartialEq)]
pub enum LiquidTheme {
    LiquidSignature = 0,
    Obsidian = 1,
    Silver = 2,
    Lite = 3,
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct ComponentState {
    pub hovered: c_int,
    pub pressed: c_int,
    pub focused: c_int,
    pub selected: c_int,
    pub disabled: c_int,
    pub anim_progress: c_float,
}

impl Default for ComponentState {
    fn default() -> Self {
        Self {
            hovered: 0,
            pressed: 0,
            focused: 0,
            selected: 0,
            disabled: 0,
            anim_progress: 0.0,
        }
    }
}

pub mod theme;
pub mod palette;
pub mod geometry;
pub mod layout;
pub mod state;
pub mod events;
pub mod resources;
pub mod materials;
pub mod components;
pub mod animation;
pub mod accessibility;
pub mod invalidation;
pub mod composition;

pub use palette::Palette;
pub use geometry::{VectorPath, RoundedRect, PathCommand, PathSegment, IconBuilder};
pub use layout::{FlexContainer, FlexItem, FlexDirection, JustifyContent, AlignItems, LayoutDirection};
pub use state::{ComponentInstance, VisualState};
pub use events::{InputEvent, EventType, MouseButton, KeyModifiers, FocusManager};
pub use resources::{BrushKey, GradientKey, GeometryKey};
pub use materials::{Material, MaterialKind};
pub use components::{ComponentKind, ComponentRect, ComponentMetrics};
pub use animation::{AnimTiming, Easing, Animation, ComponentAnimations};
pub use accessibility::{AccessibilityPrefs, AccessibleState, AccessibleRole, ROLE_BUTTON, ROLE_LINK, ROLE_TAB, ROLE_TAB_LIST, ROLE_MENU, ROLE_MENU_ITEM, ROLE_DIALOG, ROLE_TOOLTIP, ROLE_TEXT, ROLE_EDIT, ROLE_SLIDER, ROLE_TOGGLE, ROLE_SCROLLBAR, ROLE_SEPARATOR, ROLE_GROUP};
pub use invalidation::{DirtyRect, InvalidationConfig};
pub use composition::{CompositionTarget, BackdropConfig};

// Re-export commonly used types
pub use geometry::{VectorPath as GeoVectorPath, RoundedRect as GeoRoundedRect};