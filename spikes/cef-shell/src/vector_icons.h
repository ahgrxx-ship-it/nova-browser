#pragma once
#include <d2d1.h>
#include <wrl/client.h>
#include <cmath>

namespace nort {
enum class Glyph { Back, Forward, Reload, Search, Star, Download, Profile, Menu, Plus, Chevron, Close };

inline bool DrawGlyph(HDC dc, const RECT& rect, Glyph glyph, COLORREF ink, bool marked = false) {
  using Microsoft::WRL::ComPtr;
  struct Resources {
    ComPtr<ID2D1Factory> factory;
    ComPtr<ID2D1DCRenderTarget> target;
    ComPtr<ID2D1SolidColorBrush> brush;
    ComPtr<ID2D1StrokeStyle> stroke;
    bool Ensure() {
      if (!factory && FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, factory.GetAddressOf()))) return false;
      if (!stroke && FAILED(factory->CreateStrokeStyle(
          D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,
                                      D2D1_LINE_JOIN_ROUND), nullptr, 0, stroke.GetAddressOf()))) return false;
      const auto properties = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
          D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE),96,96);
      if (!target && FAILED(factory->CreateDCRenderTarget(&properties, target.GetAddressOf()))) return false;
      return brush || SUCCEEDED(target->CreateSolidColorBrush(D2D1::ColorF(0xffffff),brush.GetAddressOf()));
    }
  };
  static thread_local Resources resources;
  if (!resources.Ensure() || FAILED(resources.target->BindDC(dc,&rect))) return false;
  auto* target=resources.target.Get();
  auto* brush=resources.brush.Get();
  auto* stroke=resources.stroke.Get();
  const float width=static_cast<float>(rect.right-rect.left);
  const float height=static_cast<float>(rect.bottom-rect.top);
  const float scale=(width<height?width:height)/32.0f;
  target->BeginDraw();
  target->SetTransform(D2D1::Matrix3x2F::Scale(scale,scale)*D2D1::Matrix3x2F::Translation(width*.5f,height*.5f));
  brush->SetColor(D2D1::ColorF(GetRValue(ink)/255.f,GetGValue(ink)/255.f,GetBValue(ink)/255.f));
  const auto line=[&](float x,float y,float a,float b) {
    target->DrawLine(D2D1::Point2F(x,y),D2D1::Point2F(a,b),brush,1.55f,stroke);
  };
  const auto circle=[&](float x,float y,float r,bool fill=false) {
    const auto shape=D2D1::Ellipse(D2D1::Point2F(x,y),r,r);
    if(fill) target->FillEllipse(shape,brush);
    else target->DrawEllipse(shape,brush,1.55f,stroke);
  };
  switch(glyph) {
    case Glyph::Back: case Glyph::Forward: {
      const float direction=glyph==Glyph::Back?-1.f:1.f;
      line(-6,0,6,0);line(6*direction,0,1*direction,-5);line(6*direction,0,1*direction,5);break;
    }
    case Glyph::Plus: line(-5,0,5,0);line(0,-5,0,5);break;
    case Glyph::Close: line(-4,-4,4,4);line(-4,4,4,-4);break;
    case Glyph::Menu: for(int i=-1;i<=1;++i)circle(static_cast<float>(i)*4,0,1,true);break;
    case Glyph::Search: circle(-2,-2,5);line(2,2,7,7);break;
    case Glyph::Chevron: line(-5,-2,0,3);line(0,3,5,-2);break;
    case Glyph::Reload: {
      for(int i=0;i<24;++i) {
        const float a=static_cast<float>(i)*0.22f,b=static_cast<float>(i+1)*0.22f;
        line(6*std::cos(a),6*std::sin(a),6*std::cos(b),6*std::sin(b));
      }
      line(6,-6,6,-1);line(6,-1,1,-1);break;
    }
    case Glyph::Download:
      line(0,-7,0,3);line(-4,-1,0,3);line(0,3,4,-1);
      line(-7,3,-7,7);line(-7,7,7,7);line(7,7,7,3);
      if(marked)circle(8,-7,1.8f,true);
      break;
    case Glyph::Profile:
      circle(0,0,8);circle(0,-2.5f,2.4f);
      line(-4,5,-2.5f,2.5f);line(-2.5f,2.5f,2.5f,2.5f);line(2.5f,2.5f,4,5);break;
    case Glyph::Star:
      for(int i=0;i<10;++i) {
        const float a=static_cast<float>(i)*.6283185f-1.5707963f,b=a+.6283185f;
        const float r=i%2?3.8f:8.f,s=i%2?8.f:3.8f;
        line(r*std::cos(a),r*std::sin(a),s*std::cos(b),s*std::sin(b));
      }
      if(marked)circle(0,0,2.5f,true);
      break;
  }
  if (SUCCEEDED(target->EndDraw())) return true;
  resources.brush.Reset();
  resources.target.Reset();
  return false;
}
}
