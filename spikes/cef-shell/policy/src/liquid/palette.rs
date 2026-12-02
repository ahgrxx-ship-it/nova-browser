// Liquid palette - centralized color definitions.

use crate::liquid::{c_float, ColorF, LiquidTheme, PointF, RectF, SizeF};

impl ColorF {
    pub const fn new(r: c_float, g: c_float, b: c_float, a: c_float) -> Self {
        Self { r, g, b, a }
    }

    pub fn from_hex(hex: u32) -> Self {
        let r = ((hex >> 24) & 0xFF) as f32 / 255.0;
        let g = ((hex >> 16) & 0xFF) as f32 / 255.0;
        let b = ((hex >> 8) & 0xFF) as f32 / 255.0;
        let a = (hex & 0xFF) as f32 / 255.0;
        Self { r, g, b, a }
    }
}

pub fn theme_palette(theme: LiquidTheme) -> Palette {
    match theme {
        LiquidTheme::LiquidSignature => Palette {
            obsidian: ColorF::from_hex(0x09090BFF),
            carbon: ColorF::from_hex(0x111113FF),
            graphite: ColorF::from_hex(0x1B1B1EFF),
            smoke: ColorF::from_hex(0x303034FF),
            silver: ColorF::from_hex(0xD6D6D8FF),
            text: ColorF::from_hex(0xF5F5F5FF),
            muted: ColorF::from_hex(0xA7A7ABFF),
            border: ColorF {
                r: 1.0,
                g: 1.0,
                b: 1.0,
                a: 0.07,
            },
            surface_glass: true,
        },
        LiquidTheme::Obsidian => Palette {
            obsidian: ColorF::from_hex(0x020202FF),
            carbon: ColorF::from_hex(0x050505FF),
            graphite: ColorF::from_hex(0x080808FF),
            smoke: ColorF::from_hex(0x121212FF),
            silver: ColorF::from_hex(0x707070FF),
            text: ColorF::from_hex(0xF0F0F0FF),
            muted: ColorF::from_hex(0x888888FF),
            border: ColorF {
                r: 1.0,
                g: 1.0,
                b: 1.0,
                a: 0.05,
            },
            surface_glass: false,
        },
        LiquidTheme::Silver => Palette {
            obsidian: ColorF::from_hex(0xFAFAFAFF),
            carbon: ColorF::from_hex(0xF0F0F0FF),
            graphite: ColorF::from_hex(0xE0E0E0FF),
            smoke: ColorF::from_hex(0xD0D0D0FF),
            silver: ColorF::from_hex(0x808080FF),
            text: ColorF::from_hex(0x1A1A1AFF),
            muted: ColorF::from_hex(0x666666FF),
            border: ColorF {
                r: 0.0,
                g: 0.0,
                b: 0.0,
                a: 0.10,
            },
            surface_glass: false,
        },
        LiquidTheme::Lite => Palette {
            obsidian: ColorF::from_hex(0x09090BFF),
            carbon: ColorF::from_hex(0x111113FF),
            graphite: ColorF::from_hex(0x1B1B1EFF),
            smoke: ColorF::from_hex(0x303034FF),
            silver: ColorF::from_hex(0xD6D6D8FF),
            text: ColorF::from_hex(0xF5F5F5FF),
            muted: ColorF::from_hex(0xA7A7ABFF),
            border: ColorF {
                r: 1.0,
                g: 1.0,
                b: 1.0,
                a: 0.07,
            },
            surface_glass: false,
        },
    }
}

#[derive(Debug, Copy, Clone)]
pub struct Palette {
    pub obsidian: ColorF,
    pub carbon: ColorF,
    pub graphite: ColorF,
    pub smoke: ColorF,
    pub silver: ColorF,
    pub text: ColorF,
    pub muted: ColorF,
    pub border: ColorF,
    pub surface_glass: bool,
}

impl Palette {
    pub fn mix(&self, a: ColorF, b: ColorF, t: f32) -> ColorF {
        ColorF {
            r: a.r + (b.r - a.r) * t,
            g: a.g + (b.g - a.g) * t,
            b: a.b + (b.b - a.b) * t,
            a: a.a + (b.a - a.a) * t,
        }
    }

    pub fn alpha(&self, color: ColorF, alpha: f32) -> ColorF {
        ColorF {
            r: color.r,
            g: color.g,
            b: color.b,
            a: alpha,
        }
    }
}
