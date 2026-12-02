#ifndef CORETEMP_SURFACE_H
#define CORETEMP_SURFACE_H

#include "Platform.h"
#include <cstdint>

namespace coretemp {

class Surface {
public:
    Surface() = default;
    Surface(const Surface&) = delete;
    Surface& operator=(const Surface&) = delete;
    ~Surface() { release(); }

    bool create(HDC ref, int w, int h, HFONT font);

    void release();

    bool valid() const { return px_ != nullptr; }
    HDC  dc() const { return dc_; }
    int  width() const { return w_; }
    int  height() const { return h_; }
    std::uint32_t* pixels() { return px_; }
    const std::uint32_t* pixels() const { return px_; }
    std::uint32_t& at(int x, int y) { return px_[static_cast<size_t>(y) * static_cast<size_t>(w_) + static_cast<size_t>(x)]; }
    std::uint32_t  at(int x, int y) const { return px_[static_cast<size_t>(y) * static_cast<size_t>(w_) + static_cast<size_t>(x)]; }

    /* alpha-blend one pixel */
    void put(int x, int y, float r, float g, float b, float a);

private:
    HDC dc_ = nullptr;
    HBITMAP bmp_ = nullptr, old_ = nullptr;
    std::uint32_t* px_ = nullptr;
    int w_ = 0, h_ = 0;
};

}  // namespace coretemp

#endif  // CORETEMP_SURFACE_H
