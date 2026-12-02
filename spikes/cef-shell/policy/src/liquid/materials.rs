// Liquid material engine.
// Defines premium material layers with tints, opacity, borders, reflections, shadows.

use crate::liquid::{ColorF, LiquidTheme, Palette};

#[derive(Debug, Copy, Clone)]
pub struct Material {
    pub name: &'static str,
    pub tint: ColorF,
    pub opacity: f32,
    pub border_color: ColorF,
    pub border_width: f32,
    pub reflection_intensity: f32,
    pub shadow_elevation: u8,
    pub inner_shadow: bool,
    pub glass_enabled: bool,
}

impl Material {
    pub fn from_theme(theme: LiquidTheme, kind: MaterialKind) -> Self {
        let palette = theme.palette();
        match kind {
            MaterialKind::LiquidDark => Material {
                name: "Liquid Dark",
                tint: palette.graphite,
                opacity: 0.95,
                border_color: palette.border,
                border_width: 1.0,
                reflection_intensity: 0.08,
                shadow_elevation: 4,
                inner_shadow: true,
                glass_enabled: true,
            },
            MaterialKind::FrostedGlass => Material {
                name: "Frosted Glass",
                tint: palette.carbon,
                opacity: 0.75,
                border_color: ColorF {
                    r: 1.0,
                    g: 1.0,
                    b: 1.0,
                    a: 0.10,
                },
                border_width: 1.0,
                reflection_intensity: 0.12,
                shadow_elevation: 3,
                inner_shadow: true,
                glass_enabled: true,
            },
            MaterialKind::SmokedGlass => Material {
                name: "Smoked Glass",
                tint: palette.smoke,
                opacity: 0.65,
                border_color: ColorF {
                    r: 1.0,
                    g: 1.0,
                    b: 1.0,
                    a: 0.08,
                },
                border_width: 1.0,
                reflection_intensity: 0.06,
                shadow_elevation: 2,
                inner_shadow: false,
                glass_enabled: true,
            },
            MaterialKind::ObsidianSolid => Material {
                name: "Obsidian Solid",
                tint: palette.obsidian,
                opacity: 1.0,
                border_color: palette.border,
                border_width: 1.0,
                reflection_intensity: 0.0,
                shadow_elevation: 0,
                inner_shadow: false,
                glass_enabled: false,
            },
            MaterialKind::SilverGlass => Material {
                name: "Silver Glass",
                tint: palette.silver,
                opacity: 0.30,
                border_color: ColorF {
                    r: 1.0,
                    g: 1.0,
                    b: 1.0,
                    a: 0.15,
                },
                border_width: 1.0,
                reflection_intensity: 0.18,
                shadow_elevation: 2,
                inner_shadow: true,
                glass_enabled: true,
            },
            MaterialKind::LiteSolid => Material {
                name: "Lite Solid",
                tint: palette.carbon,
                opacity: 1.0,
                border_color: palette.border,
                border_width: 1.0,
                reflection_intensity: 0.0,
                shadow_elevation: 0,
                inner_shadow: false,
                glass_enabled: false,
            },
        }
    }
}

#[derive(Debug, Copy, Clone, PartialEq)]
pub enum MaterialKind {
    LiquidDark,
    FrostedGlass,
    SmokedGlass,
    ObsidianSolid,
    SilverGlass,
    LiteSolid,
}
