// Liquid geometry engine.
// Vector path construction, D2D geometry creation, and caching.

use crate::liquid::{c_float, c_int, PointF, RectF, SizeF};

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub enum PathCommand {
    MoveTo = 0,
    LineTo = 1,
    CubicTo = 2,
    QuadraticTo = 3,
    ArcTo = 4,
    Close = 5,
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct PathSegment {
    pub command: PathCommand,
    pub points: [PointF; 3],
    pub point_count: c_int,
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct VectorPath {
    pub segments: [PathSegment; 32],
    pub segment_count: c_int,
    pub fill_rule: c_int,
}

impl VectorPath {
    pub fn new() -> Self {
        Self {
            segments: [PathSegment {
                command: PathCommand::MoveTo,
                points: [
                    PointF { x: 0.0, y: 0.0 },
                    PointF { x: 0.0, y: 0.0 },
                    PointF { x: 0.0, y: 0.0 },
                ],
                point_count: 0,
            }; 32],
            segment_count: 0,
            fill_rule: 0,
        }
    }

    pub fn move_to(&mut self, x: c_float, y: c_float) -> &mut Self {
        let idx = self.segment_count as usize;
        if idx < 32 {
            self.segments[idx] = PathSegment {
                command: PathCommand::MoveTo,
                points: [
                    PointF { x, y },
                    PointF { x: 0.0, y: 0.0 },
                    PointF { x: 0.0, y: 0.0 },
                ],
                point_count: 1,
            };
            self.segment_count += 1;
        }
        self
    }

    pub fn line_to(&mut self, x: c_float, y: c_float) -> &mut Self {
        let idx = self.segment_count as usize;
        if idx < 32 {
            self.segments[idx] = PathSegment {
                command: PathCommand::LineTo,
                points: [
                    PointF { x, y },
                    PointF { x: 0.0, y: 0.0 },
                    PointF { x: 0.0, y: 0.0 },
                ],
                point_count: 1,
            };
            self.segment_count += 1;
        }
        self
    }

    pub fn cubic_to(
        &mut self,
        x1: c_float,
        y1: c_float,
        x2: c_float,
        y2: c_float,
        x3: c_float,
        y3: c_float,
    ) -> &mut Self {
        let idx = self.segment_count as usize;
        if idx < 32 {
            self.segments[idx] = PathSegment {
                command: PathCommand::CubicTo,
                points: [
                    PointF { x: x1, y: y1 },
                    PointF { x: x2, y: y2 },
                    PointF { x: x3, y: y3 },
                ],
                point_count: 3,
            };
            self.segment_count += 1;
        }
        self
    }

    pub fn arc_to(
        &mut self,
        x: c_float,
        y: c_float,
        radius_x: c_float,
        radius_y: c_float,
        rotation: c_float,
        large_arc: c_int,
        sweep: c_int,
    ) -> &mut Self {
        let idx = self.segment_count as usize;
        if idx < 32 {
            self.segments[idx] = PathSegment {
                command: PathCommand::ArcTo,
                points: [
                    PointF { x, y },
                    PointF {
                        x: radius_x,
                        y: radius_y,
                    },
                    PointF {
                        x: rotation,
                        y: if large_arc != 0 { 1.0 } else { 0.0 },
                    },
                ],
                point_count: 3,
            };
            self.segment_count += 1;
        }
        self
    }

    pub fn close(&mut self) -> &mut Self {
        let idx = self.segment_count as usize;
        if idx < 32 {
            self.segments[idx] = PathSegment {
                command: PathCommand::Close,
                points: [
                    PointF { x: 0.0, y: 0.0 },
                    PointF { x: 0.0, y: 0.0 },
                    PointF { x: 0.0, y: 0.0 },
                ],
                point_count: 0,
            };
            self.segment_count += 1;
        }
        self
    }
}

#[repr(C)]
#[derive(Debug, Copy, Clone)]
pub struct RoundedRect {
    pub rect: crate::liquid::RectF,
    pub radius_x: c_float,
    pub radius_y: c_float,
}

impl RoundedRect {
    pub fn new(rect: crate::liquid::RectF, radius: c_float) -> Self {
        Self {
            rect,
            radius_x: radius,
            radius_y: radius,
        }
    }

    pub fn to_path(&self) -> VectorPath {
        let mut path = VectorPath::new();
        let r = self.rect;
        let rx = self.radius_x.min((r.right - r.left) * 0.5);
        let ry = self.radius_y.min((r.bottom - r.top) * 0.5);

        path.move_to(r.left + rx, r.top)
            .line_to(r.right - rx, r.top)
            .arc_to(r.right, r.top + ry, rx, ry, 0.0, 0, 1)
            .line_to(r.right, r.bottom - ry)
            .arc_to(r.right - rx, r.bottom, rx, ry, 0.0, 0, 1)
            .line_to(r.left + rx, r.bottom)
            .arc_to(r.left, r.bottom - ry, rx, ry, 0.0, 0, 1)
            .line_to(r.left, r.top + ry)
            .arc_to(r.left + rx, r.top, rx, ry, 0.0, 0, 1)
            .close();
        path
    }
}

// Icon geometry builders
pub struct IconBuilder;

impl IconBuilder {
    pub fn back_arrow(size: c_float) -> VectorPath {
        let mut path = VectorPath::new();
        let s = size;
        let cx = s * 0.5;
        let cy = s * 0.5;
        let w = s * 0.5;
        let h = s * 0.35;

        path.move_to(cx + w * 0.3, cy - h)
            .line_to(cx - w * 0.3, cy)
            .line_to(cx + w * 0.3, cy + h);
        path
    }

    pub fn forward_arrow(size: c_float) -> VectorPath {
        let mut path = VectorPath::new();
        let s = size;
        let cx = s * 0.5;
        let cy = s * 0.5;
        let w = s * 0.5;
        let h = s * 0.35;

        path.move_to(cx - w * 0.3, cy - h)
            .line_to(cx + w * 0.3, cy)
            .line_to(cx - w * 0.3, cy + h);
        path
    }

    pub fn reload(size: c_float) -> VectorPath {
        let mut path = VectorPath::new();
        let s = size;
        let cx = s * 0.5;
        let cy = s * 0.5;
        let r = s * 0.35;

        path.move_to(cx + r, cy)
            .arc_to(cx, cy, r, r, 0.0, 0, 1)
            .line_to(cx + r * 0.7, cy - r * 0.7);
        path
    }

    pub fn home(size: c_float) -> VectorPath {
        let mut path = VectorPath::new();
        let s = size;
        let cx = s * 0.5;
        let cy = s * 0.5;
        let w = s * 0.4;
        let h = s * 0.35;

        path.move_to(cx - w, cy)
            .line_to(cx, cy - h)
            .line_to(cx + w, cy)
            .line_to(cx + w * 0.5, cy)
            .line_to(cx + w * 0.5, cy + h)
            .line_to(cx - w * 0.5, cy + h)
            .line_to(cx - w * 0.5, cy)
            .close();
        path
    }

    pub fn star(size: c_float, filled: bool) -> VectorPath {
        let mut path = VectorPath::new();
        let s = size;
        let cx = s * 0.5;
        let cy = s * 0.5;
        let r_outer = s * 0.4;
        let r_inner = s * 0.18;

        for i in 0..5 {
            let angle_outer =
                (i as f32 * 2.0 * std::f32::consts::PI / 5.0) - std::f32::consts::PI / 2.0;
            let angle_inner = angle_outer + std::f32::consts::PI / 5.0;

            let x_outer = cx + angle_outer.cos() * r_outer;
            let y_outer = cy + angle_outer.sin() * r_outer;
            let x_inner = cx + angle_inner.cos() * r_inner;
            let y_inner = cy + angle_inner.sin() * r_inner;

            if i == 0 {
                path.move_to(x_outer, y_outer);
            } else {
                path.line_to(x_outer, y_outer);
            }
            path.line_to(x_inner, y_inner);
        }
        path.close();
        path
    }

    pub fn download(size: c_float) -> VectorPath {
        let mut path = VectorPath::new();
        let s = size;
        let cx = s * 0.5;
        let cy = s * 0.5;
        let w = s * 0.3;
        let h = s * 0.4;

        path.move_to(cx, cy - h)
            .line_to(cx, cy + h * 0.3)
            .move_to(cx - w, cy + h * 0.3)
            .line_to(cx, cy + h)
            .line_to(cx + w, cy + h * 0.3);
        path
    }

    pub fn profile(size: c_float) -> VectorPath {
        let mut path = VectorPath::new();
        let s = size;
        let cx = s * 0.5;
        let cy = s * 0.5;
        let r_head = s * 0.18;
        let r_body = s * 0.35;

        // Head
        path.move_to(cx + r_head, cy - r_body)
            .arc_to(cx, cy - r_body, r_head, r_head, 0.0, 0, 1);
        // Body
        path.move_to(cx - r_body, cy + r_body).arc_to(
            cx,
            cy + r_body * 0.5,
            r_body,
            r_body * 0.5,
            0.0,
            0,
            1,
        );
        path
    }

    pub fn menu(size: c_float) -> VectorPath {
        let mut path = VectorPath::new();
        let s = size;
        let cx = s * 0.5;
        let cy = s * 0.5;
        let w = s * 0.5;
        let h = s * 0.08;
        let gap = s * 0.12;

        for i in 0..3 {
            let y = cy - gap + i as f32 * gap;
            path.move_to(cx - w, y).line_to(cx + w, y);
        }
        path
    }

    pub fn plus(size: c_float) -> VectorPath {
        let mut path = VectorPath::new();
        let s = size;
        let cx = s * 0.5;
        let cy = s * 0.5;
        let len = s * 0.3;

        path.move_to(cx - len, cy)
            .line_to(cx + len, cy)
            .move_to(cx, cy - len)
            .line_to(cx, cy + len);
        path
    }

    pub fn close(size: c_float) -> VectorPath {
        let mut path = VectorPath::new();
        let s = size;
        let cx = s * 0.5;
        let cy = s * 0.5;
        let len = s * 0.3;

        path.move_to(cx - len, cy - len)
            .line_to(cx + len, cy + len)
            .move_to(cx + len, cy - len)
            .line_to(cx - len, cy + len);
        path
    }

    pub fn history(size: c_float) -> VectorPath {
        let mut path = VectorPath::new();
        let s = size;
        let cx = s * 0.5;
        let cy = s * 0.5;
        let r = s * 0.35;

        path.move_to(cx + r, cy)
            .arc_to(cx, cy, r, r, 0.0, 0, 1)
            .line_to(cx, cy - r * 0.5)
            .line_to(cx - r * 0.5, cy);
        path
    }

    pub fn feather(size: c_float) -> VectorPath {
        let mut path = VectorPath::new();
        let s = size;
        let cx = s * 0.5;
        let cy = s * 0.5;
        let len = s * 0.45;
        let w = s * 0.15;

        // Central shaft
        path.move_to(cx, cy - len).line_to(cx, cy + len * 0.5);

        // Barbs
        for i in 0..4 {
            let y = cy - len + i as f32 * len * 0.25;
            let angle = if i % 2 == 0 { 0.5 } else { -0.5 };
            let x_offset = angle * w;
            path.move_to(cx, y).line_to(cx + x_offset, y + w * 0.5);
        }
        path
    }

    pub fn settings(size: c_float) -> VectorPath {
        let mut path = VectorPath::new();
        let s = size;
        let cx = s * 0.5;
        let cy = s * 0.5;
        let r_outer = s * 0.4;
        let r_inner = s * 0.15;

        // Gear outer
        for i in 0..8 {
            let angle = i as f32 * std::f32::consts::PI / 4.0;
            let x1 = cx + angle.cos() * r_outer;
            let y1 = cy + angle.sin() * r_outer;
            let x2 = cx + (angle + std::f32::consts::PI / 8.0).cos() * r_inner;
            let y2 = cy + (angle + std::f32::consts::PI / 8.0).sin() * r_inner;
            let x3 = cx + (angle - std::f32::consts::PI / 8.0).cos() * r_inner;
            let y3 = cy + (angle - std::f32::consts::PI / 8.0).sin() * r_inner;

            if i == 0 {
                path.move_to(x1, y1);
            } else {
                path.line_to(x1, y1);
            }
            path.line_to(x2, y2);
            path.line_to(x3, y3);
        }
        path.close();
        path
    }
}

// Expose icon paths via FFI
#[no_mangle]
pub extern "C" fn nort_liquid_icon_back_arrow(size: c_float, out: *mut VectorPath) {
    unsafe {
        *out = IconBuilder::back_arrow(size);
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_icon_forward_arrow(size: c_float, out: *mut VectorPath) {
    unsafe {
        *out = IconBuilder::forward_arrow(size);
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_icon_reload(size: c_float, out: *mut VectorPath) {
    unsafe {
        *out = IconBuilder::reload(size);
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_icon_home(size: c_float, out: *mut VectorPath) {
    unsafe {
        *out = IconBuilder::home(size);
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_icon_star(size: c_float, filled: c_int, out: *mut VectorPath) {
    unsafe {
        *out = IconBuilder::star(size, filled != 0);
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_icon_download(size: c_float, out: *mut VectorPath) {
    unsafe {
        *out = IconBuilder::download(size);
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_icon_profile(size: c_float, out: *mut VectorPath) {
    unsafe {
        *out = IconBuilder::profile(size);
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_icon_menu(size: c_float, out: *mut VectorPath) {
    unsafe {
        *out = IconBuilder::menu(size);
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_icon_plus(size: c_float, out: *mut VectorPath) {
    unsafe {
        *out = IconBuilder::plus(size);
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_icon_close(size: c_float, out: *mut VectorPath) {
    unsafe {
        *out = IconBuilder::close(size);
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_icon_history(size: c_float, out: *mut VectorPath) {
    unsafe {
        *out = IconBuilder::history(size);
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_icon_feather(size: c_float, out: *mut VectorPath) {
    unsafe {
        *out = IconBuilder::feather(size);
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_icon_settings(size: c_float, out: *mut VectorPath) {
    unsafe {
        *out = IconBuilder::settings(size);
    }
}

#[no_mangle]
pub extern "C" fn nort_liquid_rounded_rect_path(
    rect: crate::liquid::RectF,
    radius: c_float,
    out: *mut VectorPath,
) {
    let rr = RoundedRect::new(rect, radius);
    unsafe {
        *out = rr.to_path();
    }
}
