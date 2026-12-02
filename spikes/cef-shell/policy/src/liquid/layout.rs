// Liquid layout system.
// Flexbox-inspired layout with DPI-aware coordinates, RTL support, and constraints.

use crate::liquid::{c_float, c_int, PointF, RectF, SizeF};

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub enum LayoutDirection {
    LTR = 0,
    RTL = 1,
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub enum FlexDirection {
    Row = 0,
    RowReverse = 1,
    Column = 2,
    ColumnReverse = 3,
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub enum JustifyContent {
    FlexStart = 0,
    FlexEnd = 1,
    Center = 2,
    SpaceBetween = 3,
    SpaceAround = 4,
    SpaceEvenly = 5,
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub enum AlignItems {
    FlexStart = 0,
    FlexEnd = 1,
    Center = 2,
    Stretch = 3,
    Baseline = 4,
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct FlexContainer {
    pub direction: FlexDirection,
    pub justify: JustifyContent,
    pub align: AlignItems,
    pub gap: c_float,
    pub padding: RectF, // left, top, right, bottom as padding
    pub wrap: c_int,
}

impl Default for FlexContainer {
    fn default() -> Self {
        Self {
            direction: FlexDirection::Column,
            justify: JustifyContent::FlexStart,
            align: AlignItems::Stretch,
            gap: 8.0,
            padding: RectF {
                left: 16.0,
                top: 16.0,
                right: 16.0,
                bottom: 16.0,
            },
            wrap: 0,
        }
    }
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct FlexItem {
    pub flex_grow: c_float,
    pub flex_shrink: c_float,
    pub flex_basis: c_float,
    pub align_self: AlignItems,
    pub min_size: SizeF,
    pub max_size: SizeF,
}

impl Default for FlexItem {
    fn default() -> Self {
        Self {
            flex_grow: 0.0,
            flex_shrink: 1.0,
            flex_basis: 0.0,
            align_self: AlignItems::Stretch,
            min_size: SizeF {
                width: 0.0,
                height: 0.0,
            },
            max_size: SizeF {
                width: f32::MAX,
                height: f32::MAX,
            },
        }
    }
}

// Layout computation
#[no_mangle]
pub extern "C" fn nort_liquid_layout_flex(
    container: &FlexContainer,
    items: *const FlexItem,
    item_count: c_int,
    container_size: SizeF,
    dpi: c_int,
    out_rects: *mut RectF,
) -> c_int {
    if container_size.width <= 0.0 || container_size.height <= 0.0 || item_count <= 0 {
        return 0;
    }

    let dpi_scale = dpi as f32 / 96.0;
    let gap = container.gap * dpi_scale;
    let padding = RectF {
        left: container.padding.left * dpi_scale,
        top: container.padding.top * dpi_scale,
        right: container.padding.right * dpi_scale,
        bottom: container.padding.bottom * dpi_scale,
    };

    let available_width = container_size.width - padding.left - padding.right;
    let available_height = container_size.height - padding.top - padding.bottom;

    let items_slice = unsafe { std::slice::from_raw_parts(items, item_count as usize) };
    let out_slice = unsafe { std::slice::from_raw_parts_mut(out_rects, item_count as usize) };

    // Simplified layout - row/column only
    let is_row = matches!(
        container.direction,
        FlexDirection::Row | FlexDirection::RowReverse
    );

    if is_row {
        layout_row(
            container,
            items_slice,
            available_width,
            available_height,
            gap,
            padding,
            dpi_scale,
            out_slice,
        );
    } else {
        layout_column(
            container,
            items_slice,
            available_width,
            available_height,
            gap,
            padding,
            dpi_scale,
            out_slice,
        );
    }

    item_count
}

fn layout_row(
    container: &FlexContainer,
    items: &[FlexItem],
    avail_w: f32,
    avail_h: f32,
    gap: f32,
    padding: RectF,
    dpi_scale: f32,
    out: &mut [RectF],
) {
    let count = items.len() as f32;
    let total_gap = gap * (count - 1.0).max(0.0);
    let content_w = avail_w - total_gap;

    // Calculate flex basis
    let mut total_basis = 0.0;
    let mut total_grow = 0.0;
    for item in items {
        total_basis += item.flex_basis * dpi_scale;
        total_grow += item.flex_grow;
    }

    let remaining = (content_w - total_basis).max(0.0);
    let mut x = padding.left;

    for (i, item) in items.iter().enumerate() {
        let mut w = item.flex_basis * dpi_scale;
        if total_grow > 0.0 && remaining > 0.0 {
            w += (item.flex_grow / total_grow) * remaining;
        }
        w = w.clamp(
            item.min_size.width * dpi_scale,
            item.max_size.width * dpi_scale,
        );

        let mut h = avail_h;
        match container.align {
            AlignItems::Center => {
                let item_h = item.min_size.height * dpi_scale;
                if h > item_h {
                    h = item_h;
                }
            }
            AlignItems::FlexEnd => {
                let item_h = item.min_size.height * dpi_scale;
                if h > item_h {
                    h = item_h;
                }
            }
            AlignItems::FlexStart => {
                let item_h = item.min_size.height * dpi_scale;
                if h > item_h {
                    h = item_h;
                }
            }
            _ => {} // Stretch - use full height
        }

        let y = match container.align {
            AlignItems::Center => padding.top + (avail_h - h) * 0.5,
            AlignItems::FlexEnd => padding.top + avail_h - h,
            AlignItems::FlexStart => padding.top,
            _ => padding.top, // Stretch
        };

        out[i] = RectF {
            left: x,
            top: y,
            right: x + w,
            bottom: y + h,
        };

        x += w + gap;
    }
}

fn layout_column(
    container: &FlexContainer,
    items: &[FlexItem],
    avail_w: f32,
    avail_h: f32,
    gap: f32,
    padding: RectF,
    dpi_scale: f32,
    out: &mut [RectF],
) {
    let count = items.len() as f32;
    let total_gap = gap * (count - 1.0).max(0.0);
    let content_h = avail_h - total_gap;

    let mut total_basis = 0.0;
    let mut total_grow = 0.0;
    for item in items {
        total_basis += item.flex_basis * dpi_scale;
        total_grow += item.flex_grow;
    }

    let remaining = (content_h - total_basis).max(0.0);
    let mut y = padding.top;

    for (i, item) in items.iter().enumerate() {
        let mut h = item.flex_basis * dpi_scale;
        if total_grow > 0.0 && remaining > 0.0 {
            h += (item.flex_grow / total_grow) * remaining;
        }
        h = h.clamp(
            item.min_size.height * dpi_scale,
            item.max_size.height * dpi_scale,
        );

        let mut w = avail_w;
        match container.align {
            AlignItems::Center => {
                let item_w = item.min_size.width * dpi_scale;
                if w > item_w {
                    w = item_w;
                }
            }
            AlignItems::FlexEnd => {
                let item_w = item.min_size.width * dpi_scale;
                if w > item_w {
                    w = item_w;
                }
            }
            AlignItems::FlexStart => {
                let item_w = item.min_size.width * dpi_scale;
                if w > item_w {
                    w = item_w;
                }
            }
            _ => {} // Stretch
        }

        let x = match container.align {
            AlignItems::Center => padding.left + (avail_w - w) * 0.5,
            AlignItems::FlexEnd => padding.left + avail_w - w,
            AlignItems::FlexStart => padding.left,
            _ => padding.left, // Stretch
        };

        out[i] = RectF {
            left: x,
            top: y,
            right: x + w,
            bottom: y + h,
        };

        y += h + gap;
    }
}

// Constraint-based layout for islands and tooltips
#[no_mangle]
pub extern "C" fn nort_liquid_constrain_rect(
    rect: RectF,
    container: RectF,
    margin: c_float,
    out: *mut RectF,
) {
    unsafe {
        let mut r = rect;

        // Constrain to container with margin
        let min_x = container.left + margin;
        let max_x = container.right - margin - (r.right - r.left);
        let min_y = container.top + margin;
        let max_y = container.bottom - margin - (r.bottom - r.top);

        r.left = r.left.clamp(min_x, max_x);
        r.top = r.top.clamp(min_y, max_y);
        r.right = r.left + (rect.right - rect.left);
        r.bottom = r.top + (rect.bottom - rect.top);

        *out = r;
    }
}
