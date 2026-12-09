#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// Surface.h - 32-bit DIB section with its own memory DC (RAII).

#include "core/Platform.h"
#include "ui/GfxMath.h"

namespace ct {

/* 32-bit DIB section with its own memory DC (RAII) */
class Surface {
public:
    Surface() = default;
    Surface(const Surface&) = delete;
    Surface& operator=(const Surface&) = delete;
    ~Surface() { release(); }

    bool create(HDC ref, int w, int h, HFONT font)
    {
        release();
        if (w < 1 || h < 1) return false;
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof bi.bmiHeader;
        bi.bmiHeader.biWidth = w;
        bi.bmiHeader.biHeight = -h;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        dc_ = CreateCompatibleDC(ref);
        if (dc_) bmp_ = CreateDIBSection(dc_, &bi, DIB_RGB_COLORS, reinterpret_cast<void**>(&px_), nullptr, 0);
        if (!dc_ || !bmp_ || !px_) { release(); return false; }
        old_ = static_cast<HBITMAP>(SelectObject(dc_, bmp_));
        w_ = w; h_ = h;
        SelectObject(dc_, font);
        SetBkMode(dc_, TRANSPARENT);
        return true;
    }

    void release()
    {
        if (dc_) { if (old_) SelectObject(dc_, old_); DeleteDC(dc_); }
        if (bmp_) DeleteObject(bmp_);
        dc_ = nullptr; bmp_ = nullptr; old_ = nullptr; px_ = nullptr; w_ = h_ = 0;
    }

    bool valid() const { return px_ != nullptr; }
    HDC  dc() const { return dc_; }
    int  width() const { return w_; }
    int  height() const { return h_; }
    std::uint32_t* pixels() { return px_; }
    const std::uint32_t* pixels() const { return px_; }
    std::uint32_t& at(int x, int y) { return px_[static_cast<size_t>(y) * static_cast<size_t>(w_) + static_cast<size_t>(x)]; }
    std::uint32_t  at(int x, int y) const { return px_[static_cast<size_t>(y) * static_cast<size_t>(w_) + static_cast<size_t>(x)]; }

    /* alpha-blend one pixel */
    void put(int x, int y, float r, float g, float b, float a)
    {
        if (x < 0 || y < 0 || x >= w_ || y >= h_ || a <= 0.0f) return;
        if (a > 1.0f) a = 1.0f;
        std::uint32_t& p = at(x, y);
        std::uint32_t d = p;
        float dr = static_cast<float>((d >> 16) & 255), dg = static_cast<float>((d >> 8) & 255), db = static_cast<float>(d & 255);
        dr += (r - dr) * a; dg += (g - dg) * a; db += (b - db) * a;
        p = (static_cast<std::uint32_t>(gfx::clampf(dr, 0, 255) + 0.5f) << 16) |
            (static_cast<std::uint32_t>(gfx::clampf(dg, 0, 255) + 0.5f) << 8) |
             static_cast<std::uint32_t>(gfx::clampf(db, 0, 255) + 0.5f);
    }

private:
    HDC dc_ = nullptr;
    HBITMAP bmp_ = nullptr, old_ = nullptr;
    std::uint32_t* px_ = nullptr;
    int w_ = 0, h_ = 0;
};

}  // namespace ct
