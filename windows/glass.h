#pragma once
// Pre-blurred colour fields under translucent panes. Reuse the three brushes on
// every surface, including the cursor highlight. No desktop capture or blur buffer.
struct GlassMaterial {
    ComPtr<ID2D1LinearGradientBrush> edge, film;
    ComPtr<ID2D1RadialGradientBrush> focus;
    void init() {
        if (edge && film && focus)
            return;
        D2D1_GRADIENT_STOP border[] = {{0, ColorF(0xfff8ef, .74f)},    {.13f, ColorF(0xffd5d7, .34f)},
                                       {.32f, ColorF(0xffabbe, .14f)}, {.59f, ColorF(0xffa8b7, .11f)},
                                       {.83f, ColorF(0xffbfc7, .25f)}, {1, ColorF(0xfff1ee, .57f)}};
        D2D1_GRADIENT_STOP coating[] = {{0, ColorF(0xfff5f1, .16f)},
                                        {.08f, ColorF(0xffeeef, .075f)},
                                        {.45f, ColorF(0xffdfed, .019f)},
                                        {.84f, ColorF(0xffb7cc, .003f)},
                                        {1, ColorF(0xffc2ce, .067f)}};
        D2D1_GRADIENT_STOP flare[] = {{0, ColorF(0xfff9ef, .94f)}, {1, ColorF(0xffbec9, 0.f)}};
        auto stops = [](auto &gradient) {
            ComPtr<ID2D1GradientStopCollection> s;
            check(rt->CreateGradientStopCollection(gradient, UINT(size(gradient)), &s));
            return s;
        };
        auto ramp = LinearGradientBrushProperties({0, 0}, {0, 1});
        check(rt->CreateLinearGradientBrush(ramp, stops(border).Get(), edge.ReleaseAndGetAddressOf()));
        check(rt->CreateLinearGradientBrush(ramp, stops(coating).Get(), film.ReleaseAndGetAddressOf()));
        check(rt->CreateRadialGradientBrush(RadialGradientBrushProperties({0, 0}, {0, 0}, 115, 90),
                                            stops(flare).Get(), focus.ReleaseAndGetAddressOf()));
    }
    void polish(Box b, float radius, float opacity = 1, float light = 0, bool fill = true) {
        if (b.w <= 0 || b.h <= 0 || b.y + b.h < 0 || b.y > Ht)
            return;
        init();
        auto lens = RoundedRect(b.rect(), radius, radius);
        if (fill) {
            film->SetStartPoint({b.x, b.y});
            film->SetEndPoint({b.x, b.y + b.h});
            film->SetOpacity(opacity);
            rt->FillRoundedRectangle(lens, film.Get());
        }
        edge->SetStartPoint({b.x, b.y});
        edge->SetEndPoint({b.x + b.w * .86f, b.y + b.h * .93f});
        edge->SetOpacity(opacity);
        rt->DrawRoundedRectangle(lens, edge.Get(), 1.05f);
        if (light > 0 && mx >= 0 && my >= 0) {
            focus->SetCenter({mx, my});
            focus->SetOpacity(light * .13f);
            rt->FillRoundedRectangle(lens, focus.Get());
            focus->SetOpacity(light * .64f);
            rt->DrawRoundedRectangle(lens, focus.Get(), 1.25f);
        }
    }
} liquid;
void glass(Box b, bool active = false) {
    float u = active ? motion.over(b) : 0;
    shade(b, 0x381a26, 0x211720, 17, false, .55f, .56f);
    if (u > 0)
        box(b, 0xff294d, 17, .1f * u);
    liquid.polish(b, 17, .74f, u);
}
void backdrop() {
    glow(Wd * .12f, top + 50, Wd * .37f, Ht * .61f, 0xa51030, .5f);
    glow(Wd * .82f, Ht * .34f, Wd * .42f, Ht * .59f, 0x9e0326, .51f);
    glow(Wd * .4f, Ht * .97f, Wd * .49f, Ht * .39f, 0x6b1c38, .49f);
    glow(Wd * .99f, Ht * .94f, Wd * .23f, Ht * .34f, 0x7e2734, .35f);
}
void button(Box b, W title, Task fn, Color bg = grey, Color fg = paper, float size = 14) {
    hit(b, move(fn));
    float u = motion.over(b), press = motion.push(b);
    float inset = press * 1.8f;
    b = {b.x + inset, b.y + inset - u, b.w - inset * 2, b.h - inset * 2};
    float r = b.h * .5f;
    if (bg == accent) {
        fg = paper;
        glow(b.x + b.w * .5f, b.y + r, b.w * .76f, b.h * 1.08f, 0xff002e, .32f + .2f * u);
        shade(b, 0xff294b, 0xdb002b, r);
        liquid.polish(b, r, 1, u);
    } else if (bg == paper) {
        shade(b, paper, 0xffe6ea, r);
        liquid.polish(b, r, .84f, u);
    } else {
        shade(b, 0x5a3840, 0x241820, r, false, .47f, .66f);
        liquid.polish(b, r, 1, u);
    }
    text(title, b, size, fg, 700, 1);
}
