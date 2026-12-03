#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "liquid_paint.h"

#include "liquid_tokens.h"

#include <wrl/client.h>

#include <algorithm>
#include <cmath>

namespace nort::liquid {
namespace {

using Microsoft::WRL::ComPtr;

// One render target per UI thread, rebound to the target HDC on every call.
// This mirrors the proven pattern in vector_icons.h and keeps allocations out
// of the paint path after the first frame.
struct PaintDevice {
  ComPtr<ID2D1Factory> factory;
  ComPtr<ID2D1DCRenderTarget> target;
  ComPtr<ID2D1SolidColorBrush> brush;

  bool Ready() {
    if (!factory) {
      if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
                                   factory.GetAddressOf()))) {
        return false;
      }
    }
    if (!target) {
      const auto properties = D2D1::RenderTargetProperties(
          D2D1_RENDER_TARGET_TYPE_DEFAULT,
          D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));
      if (FAILED(factory->CreateDCRenderTarget(&properties, target.GetAddressOf()))) {
        return false;
      }
    }
    if (!brush &&
        FAILED(target->CreateSolidColorBrush(D2D1::ColorF(1.0f), brush.GetAddressOf()))) {
      return false;
    }
    return true;
  }

  void Reset() {
    brush.Reset();
    target.Reset();
  }
};

bool Bind(HDC dc, const RECT& bounds, PaintDevice& device) {
  if (!device.Ready()) return false;
  if (bounds.right <= bounds.left || bounds.bottom <= bounds.top) return false;
  return SUCCEEDED(device.target->BindDC(dc, &bounds));
}

D2D1_ROUNDED_RECT RoundedF(const RECT& r, float radius, float inset) {
  return D2D1::RoundedRect(
      D2D1::RectF(static_cast<float>(r.left) + inset, static_cast<float>(r.top) + inset,
                  static_cast<float>(r.right) - inset, static_cast<float>(r.bottom) - inset),
      radius, radius);
}

ComPtr<ID2D1LinearGradientBrush> VerticalGradient(
    ID2D1RenderTarget* target, const RECT& bounds,
    const D2D1_COLOR_F& top, const D2D1_COLOR_F& bottom) {
  // The gradient used to be cached across calls, which silently painted the
  // FIRST surface's colours into every later one: the tab plate came out the
  // same shade as whatever was painted before it. Two colours are cheap; a
  // wrong colour on every control is not. The brush is rebuilt per call and the
  // coordinates follow the bounds, so a surface can never borrow another's light.
  const D2D1_GRADIENT_STOP values[2] = {{0.0f, top}, {1.0f, bottom}};
  ComPtr<ID2D1GradientStopCollection> stops;
  if (FAILED(target->CreateGradientStopCollection(values, 2, stops.GetAddressOf())) ||
      !stops) {
    return {};
  }
  ComPtr<ID2D1LinearGradientBrush> gradient;
  if (FAILED(target->CreateLinearGradientBrush(
          D2D1::LinearGradientBrushProperties(
              D2D1::Point2F(0.0f, static_cast<float>(bounds.top)),
              D2D1::Point2F(0.0f, static_cast<float>(bounds.bottom))),
          stops.Get(), gradient.GetAddressOf()))) {
    return {};
  }
  return gradient;
}

}  // namespace

SurfaceStyle CrystalSurface(float radius) {
  SurfaceStyle style;
  style.top = GlassTop();
  style.bottom = GlassBottom();
  style.border = kHairline;
  style.sheen = kSheenSoft;
  style.radius = radius;
  return style;
}

SurfaceStyle InsetSurface(float radius) {
  SurfaceStyle style;
  style.top = Mix(kCanvas, kCrystal, 0.42f);
  style.bottom = Mix(kCanvas, kSurface, 0.55f);
  style.border = kHairlineSoft;
  style.sheen = {0, 0, 0, 0};
  style.radius = radius;
  style.inner_highlight = false;
  return style;
}

SurfaceStyle AccentSurface(float radius) {
  SurfaceStyle style;
  style.top = Mix(kSilver, kGraphite, 0.18f);
  style.bottom = Mix(kSilver, kObsidian, 0.28f);
  style.border = Alpha(kSilver, 0.45f);
  style.sheen = Alpha(kText, 0.16f);
  style.radius = radius;
  return style;
}

SurfaceStyle PanelSurface(float radius) {
  SurfaceStyle style;
  style.top = Alpha(Mix(kGraphite, kCarbon, 0.12f), 0.96f);
  style.bottom = Alpha(Mix(kObsidian, kGraphite, 0.25f), 0.97f);
  style.border = Alpha(kText, 0.09f);
  style.sheen = Alpha(kText, 0.05f);
  style.radius = radius;
  return style;
}

void PaintSurface(HDC dc, const RECT& bounds, const SurfaceStyle& style) {
  static thread_local PaintDevice device;
  if (!Bind(dc, bounds, device)) return;
  auto* target = device.target.Get();
  const float inset = style.border_width > 0.0f
                          ? std::max(0.5f, style.border_width * 0.5f)
                          : 0.0f;
  target->BeginDraw();
  target->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
  const auto rect = RoundedF(bounds, style.radius, inset);
  if (auto gradient = VerticalGradient(target, bounds, style.top, style.bottom)) {
    target->FillRoundedRectangle(rect, gradient.Get());
  } else {
    device.brush->SetColor(style.top);
    target->FillRoundedRectangle(rect, device.brush.Get());
  }
  if (style.border.a > 0.0f && style.border_width > 0.0f) {
    device.brush->SetColor(style.border);
    target->DrawRoundedRectangle(rect, device.brush.Get(), style.border_width);
  }
  if (style.inner_highlight) {
    const auto inner = RoundedF(bounds, std::max(0.0f, style.radius - 1.0f),
                                inset + 1.0f);
    device.brush->SetColor(style.sheen);
    target->DrawRoundedRectangle(inner, device.brush.Get(), 1.0f);
  }
  if (FAILED(target->EndDraw())) device.Reset();
}

void PaintInnerHighlight(HDC dc, const RECT& bounds, float radius,
                         D2D1_COLOR_F color) {
  static thread_local PaintDevice device;
  if (!Bind(dc, bounds, device)) return;
  device.target->BeginDraw();
  device.brush->SetColor(color);
  device.target->DrawRoundedRectangle(RoundedF(bounds, radius, 1.0f),
                                      device.brush.Get(), 1.0f);
  if (FAILED(device.target->EndDraw())) device.Reset();
}

void PaintShadow(HDC dc, const RECT& bounds, float radius, int spread,
                 float opacity) {
  static thread_local PaintDevice device;
  if (!Bind(dc, bounds, device)) return;
  auto* target = device.target.Get();
  target->BeginDraw();
  const int layers = std::clamp(spread, 2, 10);
  for (int i = layers; i >= 1; --i) {
    const float t = static_cast<float>(i) / static_cast<float>(layers);
    const float alpha = opacity * (1.0f - t) * (1.0f - t) * 0.9f + opacity * 0.04f;
    const float inset = 1.0f + static_cast<float>(layers - i);
    const auto rect = RoundedF(bounds, radius + static_cast<float>(i) * 0.6f,
                               -inset);
    device.brush->SetColor(D2D1::ColorF(0.0f, 0.0f, 0.0f, std::clamp(alpha, 0.0f, 1.0f)));
    target->DrawRoundedRectangle(rect, device.brush.Get(), 1.6f);
  }
  if (FAILED(target->EndDraw())) device.Reset();
}

void PaintFocusGlow(HDC dc, const RECT& bounds, float radius, float opacity) {
  static thread_local PaintDevice device;
  if (!Bind(dc, bounds, device)) return;
  auto* target = device.target.Get();
  target->BeginDraw();
  device.brush->SetColor(Alpha(kSilver, opacity));
  target->DrawRoundedRectangle(RoundedF(bounds, radius, 0.75f), device.brush.Get(), 1.5f);
  device.brush->SetColor(Alpha(kSilver, opacity * 0.45f));
  target->DrawRoundedRectangle(RoundedF(bounds, radius + 1.0f, -1.0f),
                               device.brush.Get(), 2.2f);
  if (FAILED(target->EndDraw())) device.Reset();
}

void PaintDivider(HDC dc, const RECT& bounds, D2D1_COLOR_F color) {
  static thread_local PaintDevice device;
  if (!Bind(dc, bounds, device)) return;
  auto* target = device.target.Get();
  target->BeginDraw();
  device.brush->SetColor(color);
  target->DrawLine(D2D1::Point2F(static_cast<float>(bounds.left),
                                 static_cast<float>((bounds.top + bounds.bottom) / 2)),
                   D2D1::Point2F(static_cast<float>(bounds.right),
                                 static_cast<float>((bounds.top + bounds.bottom) / 2)),
                   device.brush.Get(), 1.0f);
  if (FAILED(target->EndDraw())) device.Reset();
}

}  // namespace nort::liquid
