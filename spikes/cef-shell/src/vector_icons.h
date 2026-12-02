#pragma once

// NORT Liquid vector glyphs.
//
// Original 24-unit geometry on a 32-unit optical box, drawn with Direct2D so
// every icon is resolution independent, DPI aware and free of bitmap assets.
// One stroke weight per visual layer, round caps and joins, consistent optical
// size. Iconsax/Onyx are referenced only as style direction; the paths are
// NORT's own.

#include <d2d1.h>
#include <wrl/client.h>

#include <cmath>

namespace nort {
enum class Glyph {
  Back,
  Forward,
  Reload,
  Search,
  Star,
  Download,
  Profile,
  Menu,
  Plus,
  Chevron,
  Close,
  Home,
  History,
  Restore,
  Power,
  Import,
  Settings,
  Extensions,
  Trash,
  Check,
  Globe,
  Shield,
  Feather,
  Info,
  External,
  More,
  ZoomIn,
  ZoomOut,
  ZoomReset,
  Tabs,
  Activity,
  Compass,
};

namespace detail {

constexpr float kPi = 3.14159265358979323846f;

struct GlyphDevice {
  Microsoft::WRL::ComPtr<ID2D1Factory> factory;
  Microsoft::WRL::ComPtr<ID2D1DCRenderTarget> target;
  Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
  Microsoft::WRL::ComPtr<ID2D1StrokeStyle> stroke;

  bool Ensure() {
    if (!factory &&
        FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
                                 factory.GetAddressOf()))) {
      return false;
    }
    if (!stroke &&
        FAILED(factory->CreateStrokeStyle(
            D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                                        D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND,
                                        D2D1_DASH_STYLE_SOLID),
            nullptr, 0, stroke.GetAddressOf()))) {
      return false;
    }
    if (!target) {
      const auto properties = D2D1::RenderTargetProperties(
          D2D1_RENDER_TARGET_TYPE_DEFAULT,
          D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));
      if (FAILED(factory->CreateDCRenderTarget(&properties, target.GetAddressOf()))) {
        return false;
      }
    }
    if (!brush && FAILED(target->CreateSolidColorBrush(D2D1::ColorF(1.0f),
                                                       brush.GetAddressOf()))) {
      return false;
    }
    return true;
  }

  void Reset() {
    brush.Reset();
    target.Reset();
  }
};

// Each glyph lives on a 24-unit grid. Geometry is authored inside a 16-unit
// optical box (-8..8) so 32 px controls get a 16 px mark, matching the Slate
// prototype's weight but with cleaner curves.
inline void Build(Glyph glyph, ID2D1Factory* factory, ID2D1RenderTarget* target,
                  ID2D1SolidColorBrush* brush, ID2D1StrokeStyle* style,
                  float weight, bool filled, bool marked) {
  const auto line = [&](float x, float y, float a, float b) {
    target->DrawLine(D2D1::Point2F(x, y), D2D1::Point2F(a, b), brush, weight, style);
  };
  const auto circle = [&](float x, float y, float r, bool fill = false) {
    const auto shape = D2D1::Ellipse(D2D1::Point2F(x, y), r, r);
    if (fill) target->FillEllipse(shape, brush);
    else target->DrawEllipse(shape, brush, weight, style);
  };
  const auto arc = [&](float x, float y, float r, float from, float to) {
    const auto shape = D2D1::ArcSegment(
        D2D1::Point2F(x + r * std::cos(to), y + r * std::sin(to)),
        D2D1::SizeF(r, r), 0.0f, D2D1_SWEEP_DIRECTION_CLOCKWISE,
        (to - from) <= kPi ? D2D1_ARC_SIZE_SMALL : D2D1_ARC_SIZE_LARGE);
    Microsoft::WRL::ComPtr<ID2D1PathGeometry> geometry;
    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(factory->CreatePathGeometry(geometry.GetAddressOf())) || !geometry) return;
    if (FAILED(geometry->Open(sink.GetAddressOf())) || !sink) return;
    sink->BeginFigure(D2D1::Point2F(x + r * std::cos(from), y + r * std::sin(from)),
                      D2D1_FIGURE_BEGIN_HOLLOW);
    sink->AddArc(shape);
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    if (SUCCEEDED(sink->Close())) target->DrawGeometry(geometry.Get(), brush, weight, style);
  };
  const auto polyline = [&](const D2D1_POINT_2F* points, UINT count) {
    Microsoft::WRL::ComPtr<ID2D1PathGeometry> geometry;
    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(factory->CreatePathGeometry(geometry.GetAddressOf())) || !geometry) return;
    if (FAILED(geometry->Open(sink.GetAddressOf())) || !sink) return;
    sink->BeginFigure(points[0], D2D1_FIGURE_BEGIN_HOLLOW);
    for (UINT i = 1; i < count; ++i) sink->AddLine(points[i]);
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    if (SUCCEEDED(sink->Close())) target->DrawGeometry(geometry.Get(), brush, weight, style);
  };
  const auto polygon = [&](const D2D1_POINT_2F* points, UINT count) {
    Microsoft::WRL::ComPtr<ID2D1PathGeometry> geometry;
    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(factory->CreatePathGeometry(geometry.GetAddressOf())) || !geometry) return;
    if (FAILED(geometry->Open(sink.GetAddressOf())) || !sink) return;
    sink->BeginFigure(points[0], D2D1_FIGURE_BEGIN_FILLED);
    for (UINT i = 1; i < count; ++i) sink->AddLine(points[i]);
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    if (SUCCEEDED(sink->Close())) {
      if (filled) target->FillGeometry(geometry.Get(), brush);
      else target->DrawGeometry(geometry.Get(), brush, weight, style);
    }
  };

  switch (glyph) {
    case Glyph::Back:
    case Glyph::Forward: {
      const float d = glyph == Glyph::Back ? 1.0f : -1.0f;
      const D2D1_POINT_2F points[] = {{5.0f * d, -6.0f}, {-3.0f * d, 0.0f},
                                      {5.0f * d, 6.0f}};
      polyline(points, 3);
      break;
    }
    case Glyph::Reload: {
      // Three-quarter ring with a small arrow head at the opening.
      arc(0.0f, 0.0f, 6.0f, -2.6f, 1.9f);
      const D2D1_POINT_2F head[] = {{3.9f, -5.4f}, {5.6f, -3.2f}, {3.2f, -2.2f}};
      polyline(head, 3);
      break;
    }
    case Glyph::Search:
      circle(-1.6f, -1.6f, 5.2f);
      line(2.2f, 2.2f, 7.0f, 7.0f);
      break;
    case Glyph::Star: {
      D2D1_POINT_2F points[10]{};
      for (int i = 0; i < 10; ++i) {
        const float angle = static_cast<float>(i) * 0.6283185f - kPi / 2.0f;
        const float radius = (i % 2 == 0) ? 8.0f : 3.6f;
        points[i] = D2D1::Point2F(radius * std::cos(angle), radius * std::sin(angle));
      }
      polygon(points, 10);
      break;
    }
    case Glyph::Download:
      line(0.0f, -7.0f, 0.0f, 3.0f);
      line(-4.0f, -1.0f, 0.0f, 3.0f);
      line(0.0f, 3.0f, 4.0f, -1.0f);
      line(-7.0f, 3.0f, -7.0f, 7.0f);
      line(-7.0f, 7.0f, 7.0f, 7.0f);
      line(7.0f, 7.0f, 7.0f, 3.0f);
      break;
    case Glyph::Profile:
      circle(0.0f, -3.0f, 3.0f);
      arc(0.0f, 8.0f, 7.0f, -2.55f, -0.6f);
      break;
    case Glyph::Menu:
      for (int i = -1; i <= 1; ++i) circle(static_cast<float>(i) * 4.4f, 0.0f, 1.35f, true);
      break;
    case Glyph::Plus:
      line(-5.5f, 0.0f, 5.5f, 0.0f);
      line(0.0f, -5.5f, 0.0f, 5.5f);
      break;
    case Glyph::Chevron: {
      const D2D1_POINT_2F points[] = {{-5.0f, -2.4f}, {0.0f, 3.2f}, {5.0f, -2.4f}};
      polyline(points, 3);
      break;
    }
    case Glyph::Close:
      line(-4.4f, -4.4f, 4.4f, 4.4f);
      line(-4.4f, 4.4f, 4.4f, -4.4f);
      break;
    case Glyph::Home: {
      const D2D1_POINT_2F roof[] = {{-7.0f, -0.5f}, {0.0f, -7.0f}, {7.0f, -0.5f}};
      polyline(roof, 3);
      const D2D1_POINT_2F walls[] = {{-5.2f, -1.5f}, {-5.2f, 7.0f}, {5.2f, 7.0f},
                                     {5.2f, -1.5f}};
      polyline(walls, 4);
      break;
    }
    case Glyph::History:
      circle(0.0f, 0.0f, 7.2f);
      line(-5.1f, 5.1f, -7.6f, 7.4f);
      line(-7.6f, 7.4f, -7.9f, 3.9f);
      line(0.0f, -3.6f, 0.0f, 0.4f);
      line(0.0f, 0.4f, 3.2f, 2.2f);
      break;
    case Glyph::Restore: {
      arc(0.0f, 0.0f, 6.2f, -2.2f, 2.2f);
      const D2D1_POINT_2F head[] = {{-4.3f, -5.6f}, {-6.4f, -3.4f}, {-6.6f, -6.2f}};
      polyline(head, 3);
      break;
    }
    case Glyph::Power:
      arc(0.0f, 1.2f, 6.4f, -2.36f, 0.78f);
      line(0.0f, -7.4f, 0.0f, -0.6f);
      break;
    case Glyph::Import: {
      const D2D1_POINT_2F doc[] = {{-5.6f, -7.0f}, {2.0f, -7.0f}, {5.6f, -3.4f},
                                   {5.6f, 7.0f}, {-5.6f, 7.0f}, {-5.6f, -7.0f}};
      polyline(doc, 6);
      line(2.0f, -7.0f, 2.0f, -3.4f);
      line(2.0f, -3.4f, 5.6f, -3.4f);
      line(0.0f, -0.4f, 0.0f, 4.4f);
      line(-2.4f, 2.0f, 0.0f, 4.4f);
      line(0.0f, 4.4f, 2.4f, 2.0f);
      break;
    }
    case Glyph::Settings: {
      circle(0.0f, 0.0f, 3.2f);
      for (int i = 0; i < 8; ++i) {
        const float angle = static_cast<float>(i) * kPi / 4.0f;
        line(5.9f * std::cos(angle), 5.9f * std::sin(angle),
             7.7f * std::cos(angle), 7.7f * std::sin(angle));
      }
      circle(0.0f, 0.0f, 6.1f);
      break;
    }
    case Glyph::Extensions: {
      // Puzzle piece: rounded body plus a top knob.
      line(-6.4f, -3.0f, 6.4f, -3.0f);
      line(-6.4f, -3.0f, -6.4f, 6.4f);
      line(-6.4f, 6.4f, 6.4f, 6.4f);
      line(6.4f, 6.4f, 6.4f, -3.0f);
      line(6.4f, -3.0f, 2.6f, -3.0f);
      arc(0.0f, -3.0f, 2.6f, kPi, 2.0f * kPi);
      line(-2.6f, -3.0f, -6.4f, -3.0f);
      break;
    }
    case Glyph::Trash:
      line(-6.4f, -4.6f, 6.4f, -4.6f);
      line(-2.2f, -4.6f, -2.2f, -7.0f);
      line(-2.2f, -7.0f, 2.2f, -7.0f);
      line(2.2f, -7.0f, 2.2f, -4.6f);
      line(-4.8f, -4.6f, -4.0f, 7.0f);
      line(4.8f, -4.6f, 4.0f, 7.0f);
      line(-4.0f, 7.0f, 4.0f, 7.0f);
      break;
    case Glyph::Check: {
      const D2D1_POINT_2F points[] = {{-6.2f, 0.4f}, {-1.8f, 5.0f}, {6.4f, -4.6f}};
      polyline(points, 3);
      break;
    }
    case Glyph::Globe:
      circle(0.0f, 0.0f, 7.4f);
      target->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(0.0f, 0.0f), 3.4f, 7.4f),
                          brush, weight * 0.9f, style);
      line(-7.2f, 0.0f, 7.2f, 0.0f);
      break;
    case Glyph::Shield: {
      const D2D1_POINT_2F shield[] = {{0.0f, -7.4f}, {6.6f, -4.4f}, {6.0f, 2.2f},
                                      {0.0f, 7.4f}, {-6.0f, 2.2f}, {-6.6f, -4.4f},
                                      {0.0f, -7.4f}};
      polyline(shield, 7);
      break;
    }
    case Glyph::Feather: {
      const D2D1_POINT_2F leaf[] = {{-6.4f, 6.4f}, {-4.6f, -1.0f}, {0.0f, -6.6f},
                                    {4.6f, -1.0f}, {2.0f, 4.0f}, {-6.4f, 6.4f}};
      polyline(leaf, 6);
      line(-6.4f, 6.4f, 1.6f, -1.8f);
      break;
    }
    case Glyph::Info:
      circle(0.0f, 0.0f, 7.2f);
      line(0.0f, -1.4f, 0.0f, 4.6f);
      circle(0.0f, -4.4f, 0.9f, true);
      break;
    case Glyph::External: {
      line(-2.2f, -6.8f, 6.8f, -6.8f);
      line(6.8f, -6.8f, 6.8f, 2.2f);
      line(6.8f, -6.8f, -1.0f, 0.6f);
      const D2D1_POINT_2F box[] = {{1.6f, -1.4f}, {-6.8f, -1.4f}, {-6.8f, 6.8f},
                                   {6.4f, 6.8f}, {6.4f, 1.8f}};
      polyline(box, 5);
      break;
    }
    case Glyph::More:
      for (int i = -1; i <= 1; ++i) circle(static_cast<float>(i) * 4.6f, 0.0f, 1.35f, true);
      break;
    case Glyph::ZoomIn:
    case Glyph::ZoomOut: {
      circle(-1.0f, -1.0f, 5.4f);
      line(3.0f, 3.0f, 7.2f, 7.2f);
      if (glyph == Glyph::ZoomIn) {
        line(-1.0f, -4.0f, -1.0f, 2.0f);
        line(-4.0f, -1.0f, 2.0f, -1.0f);
      } else {
        line(-4.0f, -1.0f, 2.0f, -1.0f);
      }
      break;
    }
    case Glyph::ZoomReset: {
      circle(-1.0f, -1.0f, 5.4f);
      line(3.0f, 3.0f, 7.2f, 7.2f);
      line(-3.4f, -1.0f, 1.4f, -1.0f);
      circle(-1.0f, -1.0f, 0.9f, true);
      break;
    }
    case Glyph::Tabs: {
      const D2D1_POINT_2F back[] = {{-6.6f, -4.4f}, {3.4f, -4.4f}, {3.4f, 5.6f}, {-6.6f, 5.6f}, {-6.6f, -4.4f}};
      polyline(back, 5);
      line(-3.4f, -1.6f, 6.6f, -1.6f);
      line(6.6f, -1.6f, 6.6f, 7.0f);
      line(6.6f, 7.0f, -3.4f, 7.0f);
      line(-3.4f, 7.0f, -3.4f, -1.6f);
      break;
    }
    case Glyph::Activity: {
      const D2D1_POINT_2F beat[] = {{-7.4f, 0.4f}, {-3.0f, 0.4f}, {-1.0f, -5.4f},
                                    {1.6f, 6.0f}, {3.6f, 0.4f}, {7.4f, 0.4f}};
      polyline(beat, 6);
      break;
    }
    case Glyph::Compass: {
      const D2D1_POINT_2F diamond[] = {{0.0f, -7.6f}, {6.2f, 0.0f}, {0.0f, 7.6f}, {-6.2f, 0.0f}, {0.0f, -7.6f}};
      polyline(diamond, 5);
      const D2D1_POINT_2F needle[] = {{0.0f, -4.4f}, {2.4f, 0.0f}, {0.0f, 4.4f}, {-2.4f, 0.0f}, {0.0f, -4.4f}};
      polygon(needle, 5);
      break;
    }
  }
  if (marked) circle(7.4f, -7.4f, 1.9f, true);
}

}  // namespace detail

// Draws one glyph inside `rect`. `marked` adds the small state dot used by the
// favorite and download controls. Returns false only when D2D cannot draw, in
// which case the caller may fall back to GDI.
inline bool DrawGlyphEx(HDC dc, const RECT& rect, Glyph glyph, COLORREF ink,
                        float weight = 1.7f, bool filled = false,
                        bool marked = false) {
  thread_local detail::GlyphDevice device;
  if (!device.Ensure() || FAILED(device.target->BindDC(dc, &rect))) return false;
  auto* target = device.target.Get();
  const float width = static_cast<float>(rect.right - rect.left);
  const float height = static_cast<float>(rect.bottom - rect.top);
  const float scale = (width < height ? width : height) / 32.0f;
  target->BeginDraw();
  target->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
  target->SetTransform(D2D1::Matrix3x2F::Scale(scale, scale) *
                       D2D1::Matrix3x2F::Translation(width * 0.5f, height * 0.5f));
  device.brush->SetColor(D2D1::ColorF(GetRValue(ink) / 255.0f, GetGValue(ink) / 255.0f,
                                      GetBValue(ink) / 255.0f));
  detail::Build(glyph, device.factory.Get(), target, device.brush.Get(),
                device.stroke.Get(), weight, filled, marked);
  if (SUCCEEDED(target->EndDraw())) return true;
  device.Reset();
  return false;
}

inline bool DrawGlyph(HDC dc, const RECT& rect, Glyph glyph, COLORREF ink,
                      bool marked = false) {
  return DrawGlyphEx(dc, rect, glyph, ink, 1.7f, false, marked);
}

}  // namespace nort
