#pragma once
// A single short-lived UI timer drives transitions. No frame snapshots or animation thread.
constexpr UINT_PTR frameTimer = 2;
struct Motion {
    bool enabled = true, armed = false;
    ULONGLONG until = 0, entered = 0, hovered = 0, pressed = 0, switched = 0, now = 0;
    Box target{}, previous{}, down{};
    void stop() {
        if (armed)
            KillTimer(wnd, frameTimer);
        armed = false;
        entered = hovered = pressed = switched = until = 0;
        previous = target = down = {};
    }
    void preference() {
        BOOL yes = TRUE;
        SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &yes, 0);
        enabled = yes != FALSE;
        if (!enabled)
            stop();
    }
    ULONGLONG play(unsigned duration) {
        if (!enabled || !IsWindowVisible(wnd) || IsIconic(wnd))
            return 0;
        auto t = GetTickCount64();
        until = max(until, t + duration);
        if (!armed)
            armed = SetTimer(wnd, frameTimer, 16, nullptr) != 0;
        return armed ? t : 0;
    }
    void pageChange() {
        target = previous = {};
        hovered = pressed = 0;
        entered = play(210);
    }
    void point(Box b) {
        if (target.x == b.x && target.y == b.y && target.w == b.w && target.h == b.h)
            return;
        previous = target;
        target = b;
        hovered = play(145);
    }
    void press(Box b) {
        down = b;
        pressed = play(175);
    }
    void tick() {
        if (!armed)
            return;
        if (IsIconic(wnd) || !IsWindowVisible(wnd)) {
            stop();
            return;
        }
        if (GetTickCount64() >= until) {
            KillTimer(wnd, frameTimer);
            armed = false;
        }
        refresh();
    }
    float remaining(ULONGLONG start, float duration) const {
        if (!start || !enabled)
            return 0;
        float t = clamp(1.f - float(now - start) / duration, 0.f, 1.f);
        return t * t * t;
    }
    float entry() const { return remaining(entered, 210); }
    bool same(Box a, Box b) const {
        return abs(a.x - b.x) < 1 && abs(a.y - b.y) < 1 && abs(a.w - b.w) < 1 && abs(a.h - b.h) < 1;
    }
    float over(Box b) const {
        auto u = remaining(hovered, 145);
        if (b.hot())
            return same(target, b) ? 1.f - u : 1.f;
        return same(previous, b) ? u : 0;
    }
    float push(Box b) const {
        if (!pressed || !same(down, b))
            return 0;
        float t = clamp(float(now - pressed) / 175.f, 0.f, 1.f);
        return 6.75f * t * (1 - t) * (1 - t);
    }
} motion;
