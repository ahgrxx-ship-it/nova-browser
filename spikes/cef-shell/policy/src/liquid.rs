// Liquid - NORT Browser's native UI engine.
// Modular design: theme, palette, geometry, layout, state, events, resources,
// materials, components, animation, accessibility, invalidation, composition.

use std::os::raw::{c_float, c_int};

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

pub mod accessibility;
pub mod animation;
pub mod components;
pub mod composition;
pub mod events;
pub mod geometry;
pub mod invalidation;
pub mod layout;
pub mod materials;
pub mod palette;
pub mod resources;
pub mod state;
pub mod theme;

pub use accessibility::{
    AccessibilityPrefs, AccessibleRole, AccessibleState, ROLE_BUTTON, ROLE_DIALOG, ROLE_EDIT,
    ROLE_GROUP, ROLE_LINK, ROLE_MENU, ROLE_MENU_ITEM, ROLE_SCROLLBAR, ROLE_SEPARATOR, ROLE_SLIDER,
    ROLE_TAB, ROLE_TAB_LIST, ROLE_TEXT, ROLE_TOGGLE, ROLE_TOOLTIP,
};
pub use animation::{AnimTiming, Animation, ComponentAnimations, Easing};
pub use components::{ComponentKind, ComponentMetrics, ComponentRect};
pub use composition::{BackdropConfig, CompositionTarget};
pub use events::{EventType, FocusManager, InputEvent, KeyModifiers, MouseButton};
pub use geometry::{IconBuilder, PathCommand, PathSegment, RoundedRect, VectorPath};
pub use invalidation::{DirtyRect, InvalidationConfig};
pub use layout::{
    AlignItems, FlexContainer, FlexDirection, FlexItem, JustifyContent, LayoutDirection,
};
pub use materials::{Material, MaterialKind};
pub use palette::Palette;
pub use resources::{BrushKey, GeometryKey, GradientKey};
pub use state::{ComponentInstance, VisualState};

// Re-export commonly used types
pub use geometry::{RoundedRect as GeoRoundedRect, VectorPath as GeoVectorPath};
