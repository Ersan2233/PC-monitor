#include "Surface.h"

#include "Gfx.h"

namespace coretemp {

bool Surface::create(HDC ref, int w, int h, HFONT font)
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

void Surface::release()
{
    if (dc_) { if (old_) SelectObject(dc_, old_); DeleteDC(dc_); }
    if (bmp_) DeleteObject(bmp_);
    dc_ = nullptr; bmp_ = nullptr; old_ = nullptr; px_ = nullptr; w_ = h_ = 0;
}

void Surface::put(int x, int y, float r, float g, float b, float a)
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

}  // namespace coretemp
