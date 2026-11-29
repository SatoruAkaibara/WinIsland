#pragma once
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_3.h>
#include <d2d1_1.h>
#include <dwrite.h>
#include <dcomp.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <array>
#include <vector>
#include <map>
#include <span>
#include <cstdint>
#include <string_view>
#include <string>
#include <stdexcept>
#include "core/StateArbiter.hpp"

namespace island {
class GraphicsError : public std::runtime_error {
public:
    explicit GraphicsError(HRESULT value);
    HRESULT code;
};
void check(HRESULT value);
class RenderEngine {
public:
    ~RenderEngine();
    void initialize(HWND window, UINT dpi);
    void resumeSurface(UINT dpi);
    HANDLE frameReady() const { return frameReady_; }
    std::uint64_t generation() const { return generation_; }
    void begin();
    void end(const wchar_t* capture=nullptr);
    void rounded(Rect r, float radius, unsigned color, float alpha = 1);
    void outline(Rect r, float radius, unsigned color, float width = 1);
    void text(std::wstring_view value, Rect r, unsigned color, int size = 0, bool center = false,bool wrap=false);
    void tabularText(std::wstring_view value, Rect r, unsigned color, int size = 3, DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING);
    void mediaGlyph(Rect bounds, int kind, unsigned color, float alpha = 1.f);
    void batteryGlyph(Rect bounds, float level, unsigned fill, unsigned border);
    void line(float x1, float y1, float x2, float y2, unsigned color, float width = 1);
    void ring(Rect bounds,float progress,unsigned color,float width=2);
    void glow(Rect bounds,unsigned color,float opacity=.12f);
    void pushContent(Rect clip,float radius,float opacity,float scale=1,float offsetY=0);
    void popContent();
    bool marquee(std::wstring_view value,Rect bounds,unsigned color,int size,double elapsed,bool animate);
    void icon(HICON source,Rect bounds);
    void clearIcons() { icons_.clear(); }
    void setAlbumArt(std::span<const std::uint8_t> bytes,std::uint64_t revision);
    bool album(Rect bounds,float radius=8,float opacity=1,bool outgoing=false);
    void retainAlbum();
    void clearOutgoingAlbum() {outgoingBrush_.Reset();outgoingBitmap_.Reset();}
    unsigned albumAccent() const { return albumAccent_; }
    bool hasAlbum() const { return albumBitmap_!=nullptr; }
private:
    template<class T> using Ptr = Microsoft::WRL::ComPtr<T>;
    Ptr<ID3D11Device> d3d_;
    Ptr<IDXGISwapChain1> swap_;
    Ptr<ID2D1Factory1> factory_;
    Ptr<ID2D1Device> device_;
    Ptr<ID2D1DeviceContext> context_;
    Ptr<ID2D1Bitmap1> target_;
    Ptr<ID2D1SolidColorBrush> brush_;
    Ptr<IDWriteFactory> write_;
    Ptr<IWICImagingFactory> imaging_;
    std::map<HICON,Ptr<ID2D1Bitmap>> icons_;
    Ptr<ID2D1Bitmap> albumBitmap_;
    Ptr<ID2D1BitmapBrush> albumBrush_,outgoingBrush_;
    Ptr<ID2D1Bitmap> outgoingBitmap_;
    std::vector<D2D1_MATRIX_3X2_F> transforms_;
    std::uint64_t albumRevision_=0;
    unsigned albumAccent_=0xA1A1AA;
    std::array<Ptr<IDWriteTextFormat>, 7> fonts_;
    struct TextCache { std::wstring value; int size=-1; Ptr<IDWriteTextLayout> layout; float width=0; };
    std::array<TextCache,3> textCache_;
    std::size_t textSlot_=0;
    Ptr<IDCompositionDevice> composition_;
    Ptr<IDCompositionTarget> compositionTarget_;
    Ptr<IDCompositionVisual> visual_;
    HANDLE frameReady_ = nullptr;
    std::uint64_t generation_=0;
    void saveFrame(const wchar_t* path);
    void color(unsigned rgb, float alpha = 1);
};
}
