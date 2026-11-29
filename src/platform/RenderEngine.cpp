#include "RenderEngine.hpp"
#include <cmath>
#include <cstdio>
#include "modules/MediaState.hpp"
#include "ui/FontLoader.hpp"
#include "ui/LiveActivity.hpp"

namespace island {
GraphicsError::GraphicsError(HRESULT value) : std::runtime_error("Windows graphics operation failed"), code(value) {}
void check(HRESULT value) { if (FAILED(value)) throw GraphicsError(value); }
RenderEngine::~RenderEngine() { if (frameReady_) CloseHandle(frameReady_); }
void RenderEngine::initialize(HWND window, UINT dpi) {
    // Release the previous graph in dependency order (also used after device removal / DPI change).
    if (frameReady_) { CloseHandle(frameReady_); frameReady_ = nullptr; }
    icons_.clear(); imaging_.Reset();
    transforms_.clear();clearOutgoingAlbum();albumBrush_.Reset(); albumBitmap_.Reset(); albumRevision_=0; albumAccent_=0xA1A1AA;
    visual_.Reset(); compositionTarget_.Reset(); composition_.Reset();
    for (auto& font : fonts_) font.Reset();
    for (auto& cache:textCache_) cache=TextCache{};
    write_.Reset(); brush_.Reset(); target_.Reset(); context_.Reset(); device_.Reset(); factory_.Reset(); swap_.Reset(); d3d_.Reset();
    HRESULT graphics=D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,&d3d_,nullptr,nullptr);
    if(FAILED(graphics)) graphics=D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,&d3d_,nullptr,nullptr);
    check(graphics);
    Ptr<IDXGIDevice> dxgi;
    check(d3d_.As(&dxgi));
    Ptr<IDXGIAdapter> adapter; check(dxgi->GetAdapter(&adapter));
    Ptr<IDXGIFactory2> dxgiFactory; check(adapter->GetParent(IID_PPV_ARGS(&dxgiFactory)));
    const float scale = dpi / 96.f;
    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width = static_cast<UINT>(std::lround(480 * scale));
    desc.Height = static_cast<UINT>(std::lround(200 * scale));
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1; desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; desc.BufferCount = 2;
    desc.Scaling = DXGI_SCALING_STRETCH; desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
    desc.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
    check(dxgiFactory->CreateSwapChainForComposition(d3d_.Get(), &desc, nullptr, &swap_));
    Ptr<IDXGISwapChain2> swap2; check(swap_.As(&swap2));
    check(swap2->SetMaximumFrameLatency(1));
    frameReady_ = swap2->GetFrameLatencyWaitableObject();
    if (!frameReady_) throw GraphicsError(E_HANDLE);
    D2D1_FACTORY_OPTIONS options{};
    check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), &options,
        reinterpret_cast<void**>(factory_.GetAddressOf())));
    check(factory_->CreateDevice(dxgi.Get(), &device_));
    check(device_->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &context_));
    Ptr<IDXGISurface> surface; check(swap_->GetBuffer(0, IID_PPV_ARGS(&surface)));
    const auto bitmap = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(desc.Format, D2D1_ALPHA_MODE_PREMULTIPLIED), static_cast<float>(dpi), static_cast<float>(dpi));
    check(context_->CreateBitmapFromDxgiSurface(surface.Get(), &bitmap, &target_));
    context_->SetTarget(target_.Get());
    context_->SetDpi(static_cast<float>(dpi), static_cast<float>(dpi));
    // Grayscale text keeps transparent surfaces free of ClearType color fringes.
    context_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    check(context_->CreateSolidColorBrush(D2D1::ColorF(1.f, 1.f, 1.f), &brush_));
    check(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(write_.GetAddressOf())));
    check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&imaging_)));
    const auto resolved = ui::resolveAppleFonts(write_.Get());
    constexpr float sizes[]{13.f, 38.f, 20.f, 11.f, 13.f, 17.f, 13.f};
    for (std::size_t i = 0; i < fonts_.size(); ++i) {
        const wchar_t* family = (i == 1 || i == 4) ? resolved.mono.c_str()
            : (i == 2 || i == 5) ? resolved.display.c_str() : resolved.text.c_str();
        const DWRITE_FONT_WEIGHT weight = (i == 1 || i == 5 || i == 6) ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL;
        auto* collection=(i==1 || i==4)?resolved.monoCollection.Get():(i==2 || i==5)?resolved.displayCollection.Get():resolved.textCollection.Get();
        check(write_->CreateTextFormat(family, collection, weight,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, sizes[i], L"en-US", &fonts_[i]));
        check(fonts_[i]->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER));
        check(fonts_[i]->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP));
    }
    check(DCompositionCreateDevice(dxgi.Get(), __uuidof(IDCompositionDevice), reinterpret_cast<void**>(composition_.GetAddressOf())));
    check(composition_->CreateTargetForHwnd(window, TRUE, &compositionTarget_));
    check(composition_->CreateVisual(&visual_));
    check(visual_->SetContent(swap_.Get()));
    check(compositionTarget_->SetRoot(visual_.Get()));
    check(composition_->Commit());
    ++generation_;
}
void RenderEngine::color(unsigned rgb, float alpha) {
    brush_->SetColor(D2D1::ColorF(((rgb >> 16) & 255) / 255.f, ((rgb >> 8) & 255) / 255.f, (rgb & 255) / 255.f, alpha));
}
void RenderEngine::resumeSurface(UINT dpi) {
    // Hidden composition surfaces can retain a queued Present and stop signaling
    // the latency object. Replace only the small swap surface on an event-driven
    // reveal, preserving the device, fonts, artwork and icon caches.
    context_->SetTarget(nullptr);target_.Reset();check(visual_->SetContent(nullptr));
    if(frameReady_) {CloseHandle(frameReady_);frameReady_=nullptr;}
    swap_.Reset();
    Ptr<IDXGIDevice> dxgi;check(d3d_.As(&dxgi));
    Ptr<IDXGIAdapter> adapter;check(dxgi->GetAdapter(&adapter));
    Ptr<IDXGIFactory2> factory;check(adapter->GetParent(IID_PPV_ARGS(&factory)));
    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width=static_cast<UINT>(std::lround(480*dpi/96.0));desc.Height=static_cast<UINT>(std::lround(200*dpi/96.0));
    desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;desc.SampleDesc.Count=1;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount=2;desc.Scaling=DXGI_SCALING_STRETCH;desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    desc.AlphaMode=DXGI_ALPHA_MODE_PREMULTIPLIED;desc.Flags=DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
    check(factory->CreateSwapChainForComposition(d3d_.Get(),&desc,nullptr,&swap_));
    Ptr<IDXGISwapChain2> pacing;check(swap_.As(&pacing));check(pacing->SetMaximumFrameLatency(1));
    frameReady_=pacing->GetFrameLatencyWaitableObject();if(!frameReady_) throw GraphicsError(E_HANDLE);
    Ptr<IDXGISurface> surface;check(swap_->GetBuffer(0,IID_PPV_ARGS(&surface)));
    const auto bitmap=D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET|D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(desc.Format,D2D1_ALPHA_MODE_PREMULTIPLIED),float(dpi),float(dpi));
    check(context_->CreateBitmapFromDxgiSurface(surface.Get(),&bitmap,&target_));context_->SetTarget(target_.Get());
    check(visual_->SetContent(swap_.Get()));check(composition_->Commit());++generation_;
}
void RenderEngine::begin() { textSlot_=0; context_->BeginDraw(); context_->Clear(D2D1::ColorF(0.f, 0.f, 0.f, 0.f)); }
void RenderEngine::end(const wchar_t* capture) {check(context_->EndDraw());if(capture) saveFrame(capture);check(swap_->Present(1,0));}
void RenderEngine::saveFrame(const wchar_t* path) {
    Ptr<ID3D11Texture2D> texture;check(swap_->GetBuffer(0,IID_PPV_ARGS(&texture)));
    D3D11_TEXTURE2D_DESC desc{};texture->GetDesc(&desc);desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc.MiscFlags=0;
    Ptr<ID3D11Texture2D> staging;check(d3d_->CreateTexture2D(&desc,nullptr,&staging));
    Ptr<ID3D11DeviceContext> immediate;d3d_->GetImmediateContext(&immediate);immediate->CopyResource(staging.Get(),texture.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};check(immediate->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped));
    try {
        Ptr<IWICStream> stream;check(imaging_->CreateStream(&stream));check(stream->InitializeFromFilename(path,GENERIC_WRITE));
        Ptr<IWICBitmapEncoder> encoder;check(imaging_->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder));check(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache));
        Ptr<IWICBitmapFrameEncode> frame;check(encoder->CreateNewFrame(&frame,nullptr));check(frame->Initialize(nullptr));check(frame->SetSize(desc.Width,desc.Height));
        WICPixelFormatGUID format=GUID_WICPixelFormat32bppBGRA;check(frame->SetPixelFormat(&format));
        check(frame->WritePixels(desc.Height,mapped.RowPitch,mapped.RowPitch*desc.Height,static_cast<BYTE*>(mapped.pData)));
        check(frame->Commit());check(encoder->Commit());
    } catch(...) {immediate->Unmap(staging.Get(),0);throw;}
    immediate->Unmap(staging.Get(),0);
}

void RenderEngine::rounded(Rect r, float radius, unsigned rgb, float alpha) {
    color(rgb, alpha);
    context_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.x, r.y, r.x+r.width, r.y+r.height), radius, radius), brush_.Get());
}
void RenderEngine::outline(Rect r, float radius, unsigned rgb, float width) {
    color(rgb);
    context_->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.x, r.y, r.x+r.width, r.y+r.height), radius, radius), brush_.Get(), width);
}
void RenderEngine::text(std::wstring_view value, Rect r, unsigned rgb, int size, bool center,bool wrap) {
    color(rgb); auto* font = fonts_.at(size).Get();
    check(font->SetTextAlignment(center ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_LEADING));
    check(font->SetWordWrapping(wrap?DWRITE_WORD_WRAPPING_WRAP:DWRITE_WORD_WRAPPING_NO_WRAP));
    context_->DrawText(value.data(), static_cast<UINT32>(value.size()), font,
        D2D1::RectF(r.x, r.y, r.x+r.width, r.y+r.height), brush_.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
}
void RenderEngine::tabularText(std::wstring_view value, Rect r, unsigned rgb, int size, DWRITE_TEXT_ALIGNMENT align) {
    if (value.empty()) return;
    color(rgb);
    auto* font = fonts_.at(size).Get();
    check(font->SetTextAlignment(align));
    check(font->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP));
    Ptr<IDWriteTextLayout> layout;
    check(write_->CreateTextLayout(value.data(), static_cast<UINT32>(value.size()), font,
        std::max(1.f, r.width), std::max(1.f, r.height), &layout));
    ui::applyTabularFigures(write_.Get(), layout.Get(), static_cast<UINT32>(value.size()));
    context_->DrawTextLayout(D2D1::Point2F(r.x, r.y), layout.Get(), brush_.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
}
void RenderEngine::mediaGlyph(Rect bounds, int kind, unsigned rgb, float alpha) {
    // kind: 0=Previous, 1=Play, 2=Pause, 3=Next, 4=AirPlay/Source
    color(rgb, alpha);
    const float cx = bounds.x + bounds.width * 0.5f;
    const float cy = bounds.y + bounds.height * 0.5f;
    auto fillTriangle = [&](D2D1_POINT_2F p0, D2D1_POINT_2F p1, D2D1_POINT_2F p2) {
        Ptr<ID2D1PathGeometry> path; check(factory_->CreatePathGeometry(&path));
        Ptr<ID2D1GeometrySink> sink; check(path->Open(&sink));
        sink->BeginFigure(p0, D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLine(p1);
        sink->AddLine(p2);
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        check(sink->Close());
        context_->FillGeometry(path.Get(), brush_.Get());
    };
    if (kind == 0) { // Previous: double left-pointing triangles
        fillTriangle({cx - 10.f, cy}, {cx - 1.f, cy - 6.f}, {cx - 1.f, cy + 6.f});
        fillTriangle({cx - 1.f, cy}, {cx + 8.f, cy - 6.f}, {cx + 8.f, cy + 6.f});
    } else if (kind == 1) { // Play: crisp right-pointing triangle
        fillTriangle({cx - 5.f, cy - 8.f}, {cx + 8.f, cy}, {cx - 5.f, cy + 8.f});
    } else if (kind == 2) { // Pause: two rounded vertical bars
        context_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - 6.5f, cy - 8.f, cx - 2.f, cy + 8.f), 1.5f, 1.5f), brush_.Get());
        context_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx + 2.f, cy - 8.f, cx + 6.5f, cy + 8.f), 1.5f, 1.5f), brush_.Get());
    } else if (kind == 3) { // Next: double right-pointing triangles
        fillTriangle({cx - 8.f, cy - 6.f}, {cx + 1.f, cy}, {cx - 8.f, cy + 6.f});
        fillTriangle({cx + 1.f, cy - 6.f}, {cx + 10.f, cy}, {cx + 1.f, cy + 6.f});
    } else if (kind == 4) { // AirPlay / Source: concentric arcs + bottom triangle
        for (float rad : {7.5f, 4.8f}) {
            Ptr<ID2D1PathGeometry> arc; check(factory_->CreatePathGeometry(&arc));
            Ptr<ID2D1GeometrySink> sink; check(arc->Open(&sink));
            const float a = 0.72f;
            sink->BeginFigure(D2D1::Point2F(cx - rad * std::cos(a), cy + 1.f + rad * std::sin(a)), D2D1_FIGURE_BEGIN_HOLLOW);
            sink->AddArc(D2D1::ArcSegment(
                D2D1::Point2F(cx + rad * std::cos(a), cy + 1.f + rad * std::sin(a)),
                D2D1::SizeF(rad, rad), 0.f, D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_LARGE));
            sink->EndFigure(D2D1_FIGURE_END_OPEN);
            check(sink->Close());
            context_->DrawGeometry(arc.Get(), brush_.Get(), 1.35f);
        }
        fillTriangle({cx, cy + 2.f}, {cx - 4.2f, cy + 7.5f}, {cx + 4.2f, cy + 7.5f});
    } else if(kind==5) {
        context_->DrawLine({cx-4,cy-4},{cx+4,cy+4},brush_.Get(),1.8f);
        context_->DrawLine({cx-4,cy+4},{cx+4,cy-4},brush_.Get(),1.8f);
    } else if(kind==6) {
        context_->DrawLine({cx-4,cy+4},{cx+4,cy-4},brush_.Get(),1.8f);
        context_->DrawLine({cx-2,cy-4},{cx+4,cy-4},brush_.Get(),1.8f);
        context_->DrawLine({cx+4,cy-4},{cx+4,cy+2},brush_.Get(),1.8f);
    } else if(kind==7 || kind==8) {
        context_->FillRectangle(D2D1::RectF(cx-8,cy-3,cx-4,cy+3),brush_.Get());
        fillTriangle({cx-6,cy},{cx,cy-7},{cx,cy+7});
        if(kind==7) context_->DrawLine({cx+2,cy-6},{cx+7,cy+6},brush_.Get(),1.7f);
        else {
            context_->DrawLine({cx+3,cy-4},{cx+6,cy},brush_.Get(),1.7f);
            context_->DrawLine({cx+6,cy},{cx+3,cy+4},brush_.Get(),1.7f);
        }
    }
}
void RenderEngine::batteryGlyph(Rect bounds, float level, unsigned fill, unsigned border) {
    level = std::clamp(level, 0.f, 1.f);
    const float bodyW = std::max(10.f, bounds.width - 3.5f);
    const float h = bounds.height;
    color(border, 0.85f);
    context_->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bounds.x, bounds.y, bounds.x + bodyW, bounds.y + h), 3.f, 3.f), brush_.Get(), 1.2f);
    context_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bounds.x + bodyW + 1.2f, bounds.y + h * 0.3f, bounds.x + bounds.width, bounds.y + h * 0.7f), 1.f, 1.f), brush_.Get());
    if (level > 0.01f) {
        color(fill, 1.f);
        const float fillW = std::max(2.f, (bodyW - 3.f) * level);
        context_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bounds.x + 1.5f, bounds.y + 1.5f, bounds.x + 1.5f + fillW, bounds.y + h - 1.5f), 1.8f, 1.8f), brush_.Get());
    }
}
void RenderEngine::line(float x1, float y1, float x2, float y2, unsigned rgb, float width) {
    color(rgb); context_->DrawLine(D2D1::Point2F(x1,y1), D2D1::Point2F(x2,y2), brush_.Get(), width);
}
void RenderEngine::ring(Rect r,float progress,unsigned rgb,float width) {
    progress=std::clamp(progress,0.f,1.f);
    if(progress<=0) return;
    color(rgb);
    if(progress>=.9999f) {
        context_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(r.x+r.width/2,r.y+r.height/2),r.width/2,r.height/2),brush_.Get(),width);
        return;
    }
    Ptr<ID2D1PathGeometry> path; check(factory_->CreatePathGeometry(&path));
    Ptr<ID2D1GeometrySink> sink; check(path->Open(&sink));
    const float angle=progress*6.2831853f;
    const auto center=D2D1::Point2F(r.x+r.width/2,r.y+r.height/2);
    sink->BeginFigure(D2D1::Point2F(center.x,r.y),D2D1_FIGURE_BEGIN_HOLLOW);
    sink->AddArc(D2D1::ArcSegment(D2D1::Point2F(center.x+std::sin(angle)*r.width/2,center.y-std::cos(angle)*r.height/2),
        D2D1::SizeF(r.width/2,r.height/2),0,D2D1_SWEEP_DIRECTION_CLOCKWISE,
        progress>.5f?D2D1_ARC_SIZE_LARGE:D2D1_ARC_SIZE_SMALL));
    sink->EndFigure(D2D1_FIGURE_END_OPEN); check(sink->Close());
    context_->DrawGeometry(path.Get(),brush_.Get(),width);
}
void RenderEngine::glow(Rect r,unsigned rgb,float opacity) {
    const D2D1_GRADIENT_STOP stops[]{ {0,D2D1::ColorF(rgb,opacity)}, {1,D2D1::ColorF(rgb,0)} };
    Ptr<ID2D1GradientStopCollection> colors;
    check(context_->CreateGradientStopCollection(stops,2,&colors));
    Ptr<ID2D1RadialGradientBrush> radial;
    check(context_->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(
        D2D1::Point2F(r.x+r.width/2,r.y+r.height/2),D2D1::Point2F(0,0),r.width/2,r.height/2),colors.Get(),&radial));
    context_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(r.x+r.width/2,r.y+r.height/2),r.width/2,r.height/2),radial.Get());
}
void RenderEngine::pushContent(Rect clip,float radius,float opacity,float scale,float offsetY) {
    D2D1_MATRIX_3X2_F previous;context_->GetTransform(&previous);transforms_.push_back(previous);
    Ptr<ID2D1RoundedRectangleGeometry> geometry;
    check(factory_->CreateRoundedRectangleGeometry(D2D1::RoundedRect(
        D2D1::RectF(clip.x,clip.y,clip.x+clip.width,clip.y+clip.height),radius,radius),&geometry));
    context_->PushLayer(D2D1::LayerParameters1(D2D1::InfiniteRect(),geometry.Get(),D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
        D2D1::Matrix3x2F::Identity(),std::clamp(opacity,0.f,1.f)),nullptr);
    context_->SetTransform(D2D1::Matrix3x2F::Scale(scale,scale,D2D1::Point2F(clip.x+clip.width/2,clip.y+clip.height/2))
        *D2D1::Matrix3x2F::Translation(0,offsetY)*previous);
}
void RenderEngine::popContent() { context_->SetTransform(transforms_.back());transforms_.pop_back();context_->PopLayer(); }
bool RenderEngine::marquee(std::wstring_view value,Rect r,unsigned rgb,int size,double elapsed,bool animate) {
    // Three bounded text layouts cover compact title / expanded title / artist.
    auto& cache=textCache_[textSlot_++%textCache_.size()];
    if(cache.value!=value || cache.size!=size || !cache.layout) {
        cache.value=value; cache.size=size; cache.layout.Reset();
        auto* font=fonts_.at(size).Get(); check(font->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING));
        check(font->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP));
        check(write_->CreateTextLayout(value.data(),static_cast<UINT32>(value.size()),font,8192,48,&cache.layout));
        DWRITE_TEXT_METRICS metrics{}; check(cache.layout->GetMetrics(&metrics)); cache.width=metrics.widthIncludingTrailingWhitespace;
    }
    const float overflow=std::max(0.f,cache.width-r.width);
    if(overflow<1) { text(value,r,rgb,size); return false; }
    Ptr<ID2D1GradientStopCollection> stops;
    const float edge=std::min(8.f/r.width,.25f);
    const D2D1_GRADIENT_STOP fades[]{ {0,D2D1::ColorF(1.f,1.f,1.f,0.f)}, {edge,D2D1::ColorF(1.f,1.f,1.f,1.f)},
        {1-edge,D2D1::ColorF(1.f,1.f,1.f,1.f)}, {1,D2D1::ColorF(1.f,1.f,1.f,0.f)} };
    check(context_->CreateGradientStopCollection(fades,4,&stops));
    Ptr<ID2D1LinearGradientBrush> mask;
    check(context_->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(
        D2D1::Point2F(r.x,r.y),D2D1::Point2F(r.x+r.width,r.y)),stops.Get(),&mask));
    context_->PushLayer(D2D1::LayerParameters1(D2D1::RectF(r.x,r.y,r.x+r.width,r.y+r.height),nullptr,
        D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,D2D1::Matrix3x2F::Identity(),1,mask.Get()),nullptr);
    color(rgb);
    context_->DrawTextLayout(D2D1::Point2F(r.x-(animate?marqueeOffset(overflow,elapsed):0),r.y+(r.height-48)/2),cache.layout.Get(),brush_.Get());
    context_->PopLayer();
    return animate;
}
void RenderEngine::icon(HICON source,Rect r) {
    if(!source) return;
    auto found=icons_.find(source);
    if(found==icons_.end()) {
        // At most 12 pinned icons are cached. Device recreation/reload clears GPU copies.
        if(icons_.size()>=12) return;
        Ptr<IWICBitmap> bitmap;
        if(FAILED(imaging_->CreateBitmapFromHICON(source,&bitmap))) return;
        Ptr<IWICFormatConverter> converter;
        if(FAILED(imaging_->CreateFormatConverter(&converter))) return;
        if(FAILED(converter->Initialize(bitmap.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))) return;
        Ptr<IWICBitmapScaler> scaler;
        if(FAILED(imaging_->CreateBitmapScaler(&scaler))) return;
        if(FAILED(scaler->Initialize(converter.Get(),48,48,WICBitmapInterpolationModeFant))) return;
        Ptr<ID2D1Bitmap> texture;
        if(FAILED(context_->CreateBitmapFromWicBitmap(scaler.Get(),nullptr,&texture))) return;
        found=icons_.emplace(source,std::move(texture)).first;
    }
    // Call the ID2D1RenderTarget overload, not the ID2D1DeviceContext perspective overload.
    static_cast<ID2D1RenderTarget*>(context_.Get())->DrawBitmap(found->second.Get(),
        D2D1::RectF(r.x,r.y,r.x+r.width,r.y+r.height),1,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,nullptr);
}
void RenderEngine::setAlbumArt(std::span<const std::uint8_t> bytes,std::uint64_t revision) {
    if(revision==albumRevision_) return;
    albumRevision_=revision; albumBrush_.Reset(); albumBitmap_.Reset(); albumAccent_=0xA1A1AA;
    if(bytes.empty() || bytes.size()>1024*1024) return;
    Ptr<IWICStream> stream; if(FAILED(imaging_->CreateStream(&stream))) return;
    if(FAILED(stream->InitializeFromMemory(const_cast<BYTE*>(bytes.data()),static_cast<DWORD>(bytes.size())))) return;
    Ptr<IWICBitmapDecoder> decoder;
    if(FAILED(imaging_->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder))) return;
    Ptr<IWICBitmapFrameDecode> frame; if(FAILED(decoder->GetFrame(0,&frame))) return;
    UINT width=0,height=0;
    if(FAILED(frame->GetSize(&width,&height)) || !width || !height || width>1024 || height>1024) return;
    Ptr<IWICBitmapClipper> clipper; if(FAILED(imaging_->CreateBitmapClipper(&clipper))) return;
    const UINT edge=std::min(width,height);
    const WICRect crop{static_cast<INT>((width-edge)/2),static_cast<INT>((height-edge)/2),static_cast<INT>(edge),static_cast<INT>(edge)};
    if(FAILED(clipper->Initialize(frame.Get(),&crop))) return;
    Ptr<IWICBitmapScaler> scaler; if(FAILED(imaging_->CreateBitmapScaler(&scaler))) return;
    if(FAILED(scaler->Initialize(clipper.Get(),96,96,WICBitmapInterpolationModeFant))) return;
    Ptr<IWICFormatConverter> converted; if(FAILED(imaging_->CreateFormatConverter(&converted))) return;
    if(FAILED(converted->Initialize(scaler.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))) return;
    std::array<std::uint8_t,96*96*4> pixels{};
    if(FAILED(converted->CopyPixels(nullptr,96*4,static_cast<UINT>(pixels.size()),pixels.data()))) return;
    albumAccent_=vibrantColor(pixels);
    if(FAILED(context_->CreateBitmapFromWicBitmap(converted.Get(),nullptr,&albumBitmap_))) return;
    if(FAILED(context_->CreateBitmapBrush(albumBitmap_.Get(),&albumBrush_))) albumBitmap_.Reset();
}
void RenderEngine::retainAlbum() {outgoingBitmap_=std::move(albumBitmap_);outgoingBrush_=std::move(albumBrush_);albumRevision_=0;}
bool RenderEngine::album(Rect r,float radius,float opacity,bool outgoing) {
    auto* bitmap=outgoing?outgoingBitmap_.Get():albumBitmap_.Get();
    auto* brush=outgoing?outgoingBrush_.Get():albumBrush_.Get();
    if(!bitmap || !brush) return false;
    const auto size=bitmap->GetSize();
    brush->SetTransform(D2D1::Matrix3x2F::Scale(r.width/size.width,r.height/size.height)*D2D1::Matrix3x2F::Translation(r.x,r.y));
    brush->SetOpacity(opacity);
    context_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.x,r.y,r.x+r.width,r.y+r.height),radius,radius),brush);
    return true;
}
}
