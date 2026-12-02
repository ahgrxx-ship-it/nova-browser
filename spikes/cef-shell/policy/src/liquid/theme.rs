// Liquid theme module.
// Defines the four visual themes and their palettes.

use crate::liquid::{ColorF, LiquidTheme, Palette};

impl LiquidTheme {
    pub fn palette(&self) -> Palette {
        // Delegates to palette.rs implementation
        crate::liquid::palette::theme_palette(*self)
    }
}
