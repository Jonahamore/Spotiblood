#pragma once
using namespace D2D1;
using Color = unsigned;
constexpr Color paper = 0xfffafa, sub = 0xd5c3cb, accent = 0xff2347, black = 0x100709, panel = 0x170e11,
                grey = 0x302429;
float dpi = 1, Wd = 1240, Ht = 780, side = 256, L = 292, R = 1210, C = 918, bottom = 685, mx = -1, my = -1;
const float top = 59;
ComPtr<ID2D1Factory> fac;
ComPtr<IDWriteFactory> fonts;
ComPtr<IWICImagingFactory> wic;
ComPtr<ID2D1HwndRenderTarget> screen;
ID2D1RenderTarget *rt = nullptr;
ComPtr<ID2D1SolidColorBrush> ink;
map<int, ComPtr<IDWriteTextFormat>> formats;
struct Box {
    float x, y, w, h;
    D2D1_RECT_F rect() const { return RectF(x, y, x + w, y + h); }
    bool has(float a, float b) const { return a >= x && a < x + w && b >= y && b < y + h; }
    bool hot() const { return has(mx, my); }
};
#include "motion.h"
void clip(Box b) {
    rt->PushAxisAlignedClip(b.rect(), D2D1_ANTIALIAS_MODE_ALIASED);
}
void pop() {
    rt->PopAxisAlignedClip();
}
ID2D1Brush *paint(Color c, float alpha = 1) {
    ink->SetColor(ColorF(c, alpha));
    return ink.Get();
}
void box(Box b, Color c, float radius = 0, float alpha = 1) {
    if (b.w <= 0 || b.h <= 0)
        return;
    if (radius)
        rt->FillRoundedRectangle(RoundedRect(b.rect(), radius, radius), paint(c, alpha));
    else
        rt->FillRectangle(b.rect(), paint(c, alpha));
}
void ring(Box b, Color c, float r, float width = 1) {
    rt->DrawRoundedRectangle(RoundedRect(b.rect(), r, r), paint(c), width);
}
void stroke(float x, float y, float X, float Y, Color c, float size = 1) {
    rt->DrawLine(Point2F(x, y), Point2F(X, Y), paint(c), size);
}
void circle(float x, float y, float r, Color c) {
    rt->FillEllipse(Ellipse(Point2F(x, y), r, r), paint(c));
}
void text(W s, Box b, float size = 14, Color c = paper, int weight = 400, int align = 0, bool glyph = false) {
    if (s.empty() || b.w <= 0 || b.h <= 0)
        return;
    if (!glyph && weight >= 800)
        weight = 700;
    int k = int(size * 10) * 100000 + weight * 10 + align + (glyph ? 5 : 0);
    auto &fmt = formats[k];
    if (!fmt) {
        check(fonts->CreateTextFormat(glyph           ? L"Segoe MDL2 Assets"
                                      : weight >= 900 ? L"Segoe UI Black"
                                                      : L"Segoe UI",
                                      nullptr, (DWRITE_FONT_WEIGHT)weight, DWRITE_FONT_STYLE_NORMAL,
                                      DWRITE_FONT_STRETCH_NORMAL, size, L"ru-ru", &fmt));
        fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        fmt->SetTextAlignment(align == 1   ? DWRITE_TEXT_ALIGNMENT_CENTER
                              : align == 2 ? DWRITE_TEXT_ALIGNMENT_TRAILING
                                           : DWRITE_TEXT_ALIGNMENT_LEADING);
        if (!glyph) {
            DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
            ComPtr<IDWriteInlineObject> ell;
            fonts->CreateEllipsisTrimmingSign(fmt.Get(), &ell);
            fmt->SetTrimming(&trim, ell.Get());
        }
    }
    rt->DrawTextW(s.c_str(), (UINT)s.size(), fmt.Get(), b.rect(), paint(c), D2D1_DRAW_TEXT_OPTIONS_CLIP);
}
void icon(wchar_t code, float x, float y, float size = 18, Color c = sub) {
    text(W(1, code), {x - size, y - size, 2 * size, 2 * size}, size, c, 400, 1, true);
}
void playIcon(float x, float y, float size, Color c, bool pause = false) {
    if (pause) {
        for (int i : {-1, 1})
            box({x + (i * .235f - .102f) * size, y - .41f * size, .204f * size, .82f * size}, c, 1);
        return;
    }
    ComPtr<ID2D1PathGeometry> path;
    fac->CreatePathGeometry(&path);
    ComPtr<ID2D1GeometrySink> pen;
    path->Open(&pen);
    pen->BeginFigure({x - size * .31f, y - size * .47f}, D2D1_FIGURE_BEGIN_FILLED);
    pen->AddLine({x + size * .48f, y});
    pen->AddLine({x - size * .31f, y + size * .47f});
    pen->EndFigure(D2D1_FIGURE_END_CLOSED);
    pen->Close();
    rt->FillGeometry(path.Get(), paint(c));
}
struct Hit {
    Box b;
    Task click, menu;
    W help;
    int drag = 0;
};
vector<Hit> hits;
Box bounds{0, 0, 9000, 9000};
void hit(Box b, Task fn, W help = {}, Task menu = {}, int drag = 0) {
    float y = max(b.y, bounds.y), h = min(b.y + b.h, bounds.y + bounds.h) - y;
    if (h > 0)
        hits.push_back({{b.x, y, b.w, h}, move(fn), move(menu), help, drag});
}
Hit findHit(float x, float y) {
    for (auto i = hits.rbegin(); i != hits.rend(); ++i)
        if (i->b.has(x, y))
            return *i;
    return {};
}
void shade(Box b, Color from, Color to, float radius = 0, bool horizontal = false, float a = 1, float z = 1) {
    D2D1_GRADIENT_STOP colors[] = {{0, ColorF(from, a)}, {1, ColorF(to, z)}};
    ComPtr<ID2D1GradientStopCollection> stops;
    ComPtr<ID2D1LinearGradientBrush> brush;
    if (FAILED(rt->CreateGradientStopCollection(colors, 2, &stops)))
        return;
    if (FAILED(rt->CreateLinearGradientBrush(
            LinearGradientBrushProperties({b.x, b.y},
                                          horizontal ? Point2F(b.x + b.w, b.y) : Point2F(b.x, b.y + b.h)),
            stops.Get(), &brush)))
        return;
    rt->FillRoundedRectangle(RoundedRect(b.rect(), radius, radius), brush.Get());
}
void glow(float x, float y, float rx, float ry, Color c, float opacity) {
    D2D1_GRADIENT_STOP colors[] = {{0, ColorF(c, opacity)}, {1, ColorF(c, 0)}};
    ComPtr<ID2D1GradientStopCollection> stops;
    ComPtr<ID2D1RadialGradientBrush> brush;
    if (FAILED(rt->CreateGradientStopCollection(colors, 2, &stops)))
        return;
    if (SUCCEEDED(rt->CreateRadialGradientBrush(RadialGradientBrushProperties({x, y}, {0, 0}, rx, ry),
                                                stops.Get(), &brush)))
        rt->FillEllipse(Ellipse({x, y}, rx, ry), brush.Get());
}
#include "glass.h"
void tool(float x, float y, wchar_t glyph, Task f, W hint, Color col = sub, float size = 18) {
    Box b{x - 16, y - 16, 32, 32};
    float u = motion.over(b);
    if (u > 0)
        box(b, paper, 16, .095f * u);
    icon(glyph, x, y, size + roundf(u - 2 * motion.push(b)), b.hot() ? paper : col);
    hit(b, move(f), hint);
}
using BMP = ComPtr<ID2D1Bitmap>;
BMP built[9];
map<W, pair<BMP, ULONGLONG>> cache;
set<W> pending;
ComPtr<IWICBitmap> decode(IWICImagingFactory *factory, IStream *stream) {
    ComPtr<IWICBitmapDecoder> dec;
    check(factory->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnLoad, &dec));
    ComPtr<IWICBitmapFrameDecode> frame;
    check(dec->GetFrame(0, &frame));
    ComPtr<IWICFormatConverter> convert;
    check(factory->CreateFormatConverter(&convert));
    check(convert->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0,
                              WICBitmapPaletteTypeCustom));
    ComPtr<IWICBitmap> bmp;
    check(factory->CreateBitmapFromSource(convert.Get(), WICBitmapCacheOnLoad, &bmp));
    return bmp;
}
BMP art(int n) {
    if (!built[n]) {
        auto h = FindResourceW(nullptr, MAKEINTRESOURCEW(10 + n), RT_RCDATA);
        ComPtr<IStream> stream;
        stream.Attach(
            SHCreateMemStream((BYTE *)LockResource(LoadResource(nullptr, h)), SizeofResource(nullptr, h)));
        // Convert directly into the D2D resource, with no second full-resolution cache.
        ComPtr<IWICBitmapDecoder> decoder;
        check(wic->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &decoder));
        ComPtr<IWICBitmapFrameDecode> frame;
        check(decoder->GetFrame(0, &frame));
        ComPtr<IWICFormatConverter> format;
        check(wic->CreateFormatConverter(&format));
        check(format->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr,
                                 0, WICBitmapPaletteTypeCustom));
        check(rt->CreateBitmapFromWicBitmap(format.Get(), &built[n]));
    }
    return built[n];
}
void dropImages() {
    cache.clear();
    for (auto &b : built)
        b.Reset();
    liquid = {};
    ink.Reset();
}
// A bitmap brush clips straight to the rounded rectangle without an intermediate layer.
void roundedImage(const BMP &bmp, Box b, float radius, float sourceHeight) {
    ComPtr<ID2D1BitmapBrush> brush;
    if (FAILED(rt->CreateBitmapBrush(bmp.Get(), &brush)))
        return;
    float sx = b.w / bmp->GetSize().width, sy = b.h / sourceHeight;
    brush->SetTransform(Matrix3x2F::Scale(sx, sy) * Matrix3x2F::Translation(b.x, b.y));
    rt->FillRoundedRectangle(RoundedRect(b.rect(), radius, radius), brush.Get());
}
void show(BMP bmp, Box b, float radius = 0) {
    if (!bmp)
        return;
    if (radius)
        roundedImage(bmp, b, radius, bmp->GetSize().height);
    else
        rt->DrawBitmap(bmp.Get(), b.rect());
}
void fetchArt(W key) {
    if (pending.contains(key) || pending.size() >= 30)
        return;
    pending.insert(key);
    images.push([key] {
        ComPtr<IWICBitmap> bmp;
        try {
            ComPtr<IWICImagingFactory> factory;
            check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_PPV_ARGS(&factory)));
            if (key.starts_with(L"https://")) {
                auto split = key.find('/', 8);
                auto host = lower(key.substr(8, split - 8));
                if (host.ends_with(L".scdn.co") || host.ends_with(L".spotifycdn.com") ||
                    host.ends_with(L".spotifycdn.net")) {
                    auto r = request(host, key.substr(split));
                    if (r.status == 200) {
                        ComPtr<IStream> stream;
                        stream.Attach(SHCreateMemStream((BYTE *)r.data.data(), (UINT)r.data.size()));
                        bmp = decode(factory.Get(), stream.Get());
                    }
                }
            }
        } catch (...) {
        }
        post([key, bmp] {
            pending.erase(key);
            if (!rt)
                return;
            BMP pic;
            if (bmp)
                rt->CreateBitmapFromWicBitmap(bmp.Get(), &pic);
            if (cache.size() >= 54) {
                auto it = min_element(cache.begin(), cache.end(),
                                      [](auto &a, auto &b) { return a.second.second < b.second.second; });
                cache.erase(it);
            }
            cache[key] = {pic, GetTickCount64()};
            refresh();
        });
    });
}
void coverArt(const Item &t, Box b, float radius = 5) {
    if (b.y + b.h < 0 || b.y > Ht)
        return;
    if (t.pic.size()) {
        auto it = cache.find(t.pic);
        if (it == cache.end())
            fetchArt(t.pic);
        else {
            it->second.second = GetTickCount64();
            if (it->second.first) {
                show(it->second.first, b, radius);
                return;
            }
        }
    }
    box(b, 0x2b2b2b, radius);
    icon(0xe8d6, b.x + b.w / 2, b.y + b.h / 2, min(56.f, b.h * .44f), 0xa9a9a9);
}
