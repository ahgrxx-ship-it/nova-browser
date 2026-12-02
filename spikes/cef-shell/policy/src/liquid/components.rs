// Liquid component library.
// 18 reusable components with shared materials, states, layout, accessibility.

use crate::liquid::{ColorF, ComponentState, LiquidTheme, MaterialKind, RectF, SizeF};
use std::os::raw::{c_float, c_int};

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct ComponentMetrics {
    pub radius: c_float,
    pub padding: c_float,
    pub gap: c_float,
    pub border_width: c_float,
    pub min_width: c_float,
    pub min_height: c_float,
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub enum ComponentKind {
    LiquidSurface = 0,
    LiquidPanel = 1,
    LiquidFlyout = 2,
    LiquidIsland = 3,
    LiquidButton = 4,
    LiquidIconButton = 5,
    LiquidInput = 6,
    LiquidSearch = 7,
    LiquidToggle = 8,
    LiquidSlider = 9,
    LiquidList = 10,
    LiquidSeparator = 11,
    LiquidTooltip = 12,
    LiquidDialog = 13,
    LiquidTab = 14,
    LiquidSidebar = 15,
    LiquidScrollBar = 16,
    LiquidContextMenu = 17,
}

impl ComponentKind {
    pub fn default_metrics(&self) -> ComponentMetrics {
        match self {
            ComponentKind::LiquidSurface => ComponentMetrics {
                radius: 12.0,
                padding: 16.0,
                gap: 12.0,
                border_width: 1.0,
                min_width: 0.0,
                min_height: 0.0,
            },
            ComponentKind::LiquidPanel => ComponentMetrics {
                radius: 14.0,
                padding: 20.0,
                gap: 16.0,
                border_width: 1.0,
                min_width: 200.0,
                min_height: 100.0,
            },
            ComponentKind::LiquidFlyout => ComponentMetrics {
                radius: 12.0,
                padding: 8.0,
                gap: 4.0,
                border_width: 1.0,
                min_width: 180.0,
                min_height: 36.0,
            },
            ComponentKind::LiquidIsland => ComponentMetrics {
                radius: 999.0,
                padding: 12.0,
                gap: 8.0,
                border_width: 1.0,
                min_width: 60.0,
                min_height: 44.0,
            },
            ComponentKind::LiquidButton => ComponentMetrics {
                radius: 10.0,
                padding: 12.0,
                gap: 8.0,
                border_width: 0.0,
                min_width: 80.0,
                min_height: 36.0,
            },
            ComponentKind::LiquidIconButton => ComponentMetrics {
                radius: 18.0,
                padding: 8.0,
                gap: 0.0,
                border_width: 0.0,
                min_width: 36.0,
                min_height: 36.0,
            },
            ComponentKind::LiquidInput => ComponentMetrics {
                radius: 10.0,
                padding: 10.0,
                gap: 0.0,
                border_width: 1.0,
                min_width: 200.0,
                min_height: 40.0,
            },
            ComponentKind::LiquidSearch => ComponentMetrics {
                radius: 30.0,
                padding: 16.0,
                gap: 12.0,
                border_width: 1.0,
                min_width: 300.0,
                min_height: 48.0,
            },
            ComponentKind::LiquidToggle => ComponentMetrics {
                radius: 14.0,
                padding: 4.0,
                gap: 0.0,
                border_width: 2.0,
                min_width: 44.0,
                min_height: 24.0,
            },
            ComponentKind::LiquidSlider => ComponentMetrics {
                radius: 4.0,
                padding: 8.0,
                gap: 0.0,
                border_width: 0.0,
                min_width: 120.0,
                min_height: 24.0,
            },
            ComponentKind::LiquidList => ComponentMetrics {
                radius: 8.0,
                padding: 8.0,
                gap: 4.0,
                border_width: 0.0,
                min_width: 160.0,
                min_height: 36.0,
            },
            ComponentKind::LiquidSeparator => ComponentMetrics {
                radius: 0.0,
                padding: 0.0,
                gap: 16.0,
                border_width: 0.5,
                min_width: 1.0,
                min_height: 1.0,
            },
            ComponentKind::LiquidTooltip => ComponentMetrics {
                radius: 8.0,
                padding: 8.0,
                gap: 4.0,
                border_width: 1.0,
                min_width: 40.0,
                min_height: 24.0,
            },
            ComponentKind::LiquidDialog => ComponentMetrics {
                radius: 20.0,
                padding: 24.0,
                gap: 16.0,
                border_width: 1.0,
                min_width: 320.0,
                min_height: 200.0,
            },
            ComponentKind::LiquidTab => ComponentMetrics {
                radius: 12.0,
                padding: 16.0,
                gap: 4.0,
                border_width: 0.0,
                min_width: 108.0,
                min_height: 38.0,
            },
            ComponentKind::LiquidSidebar => ComponentMetrics {
                radius: 14.0,
                padding: 12.0,
                gap: 4.0,
                border_width: 1.0,
                min_width: 48.0,
                min_height: 100.0,
            },
            ComponentKind::LiquidScrollBar => ComponentMetrics {
                radius: 4.0,
                padding: 2.0,
                gap: 0.0,
                border_width: 0.0,
                min_width: 8.0,
                min_height: 8.0,
            },
            ComponentKind::LiquidContextMenu => ComponentMetrics {
                radius: 10.0,
                padding: 6.0,
                gap: 2.0,
                border_width: 1.0,
                min_width: 160.0,
                min_height: 32.0,
            },
        }
    }

    pub fn default_material(&self) -> MaterialKind {
        match self {
            ComponentKind::LiquidSurface => MaterialKind::LiquidDark,
            ComponentKind::LiquidPanel => MaterialKind::FrostedGlass,
            ComponentKind::LiquidFlyout => MaterialKind::SmokedGlass,
            ComponentKind::LiquidIsland => MaterialKind::FrostedGlass,
            ComponentKind::LiquidButton => MaterialKind::LiquidDark,
            ComponentKind::LiquidIconButton => MaterialKind::LiquidDark,
            ComponentKind::LiquidInput => MaterialKind::SmokedGlass,
            ComponentKind::LiquidSearch => MaterialKind::FrostedGlass,
            ComponentKind::LiquidToggle => MaterialKind::LiquidDark,
            ComponentKind::LiquidSlider => MaterialKind::SmokedGlass,
            ComponentKind::LiquidList => MaterialKind::LiquidDark,
            ComponentKind::LiquidSeparator => MaterialKind::ObsidianSolid,
            ComponentKind::LiquidTooltip => MaterialKind::SmokedGlass,
            ComponentKind::LiquidDialog => MaterialKind::FrostedGlass,
            ComponentKind::LiquidTab => MaterialKind::LiquidDark,
            ComponentKind::LiquidSidebar => MaterialKind::SmokedGlass,
            ComponentKind::LiquidScrollBar => MaterialKind::ObsidianSolid,
            ComponentKind::LiquidContextMenu => MaterialKind::SmokedGlass,
        }
    }
}

// Component registry for invalidation and state management
#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct ComponentRect {
    pub bounds: RectF,
    pub theme: LiquidTheme,
    pub material: MaterialKind,
    pub state: ComponentState,
}

impl ComponentRect {
    pub fn new(bounds: RectF, theme: LiquidTheme, kind: ComponentKind) -> Self {
        Self {
            bounds,
            theme,
            material: kind.default_material(),
            state: ComponentState::default(),
        }
    }
}
