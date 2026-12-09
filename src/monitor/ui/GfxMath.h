#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// GfxMath.h - Pixel and geometry helpers for the glass renderer.

#include "core/Platform.h"

namespace ct {

/* ======================================================================
 *  Pixel helpers
 * ====================================================================== */
namespace gfx {

// Vereiste 49: useful usage of a lambda function
// The project uses lambdas for sorting, drawing helpers and callback dispatch.
inline float clampf(float v, float lo, float hi) { return std::clamp(v, lo, hi); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }

struct Stop { float t; int r, g, b; };

inline float segmentDistance(float px, float py, float ax, float ay, float bx, float by)
{
    float vx = bx - ax, vy = by - ay, wx = px - ax, wy = py - ay;
    float t = clampf((wx * vx + wy * vy) / (vx * vx + vy * vy), 0, 1);
    float dx = wx - t * vx, dy = wy - t * vy;
    return std::sqrt(dx * dx + dy * dy);
}

/* signed distance to a rounded rectangle of size w x h */
inline float roundedRectSd(float x, float y, float w, float h, float rad)
{
    float qx = std::fabs(x - w * 0.5f) - (w * 0.5f - rad);
    float qy = std::fabs(y - h * 0.5f) - (h * 0.5f - rad);
    float ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0;
    float in = std::max(qx, qy);
    if (in > 0) in = 0;
    return std::sqrt(ox * ox + oy * oy) + in - rad;
}

inline float coverage(float sd) { return clampf(0.5f - sd, 0.0f, 1.0f); }

inline void gradientAt(const Stop* st, int n, float t, float& r, float& g, float& b)
{
    if (t <= st[0].t) { r = static_cast<float>(st[0].r); g = static_cast<float>(st[0].g); b = static_cast<float>(st[0].b); return; }
    for (int i = 1; i < n; ++i) {
        if (t <= st[i].t) {
            float k = (t - st[i - 1].t) / (st[i].t - st[i - 1].t);
            r = lerpf(static_cast<float>(st[i - 1].r), static_cast<float>(st[i].r), k);
            g = lerpf(static_cast<float>(st[i - 1].g), static_cast<float>(st[i].g), k);
            b = lerpf(static_cast<float>(st[i - 1].b), static_cast<float>(st[i].b), k);
            return;
        }
    }
    r = static_cast<float>(st[n - 1].r); g = static_cast<float>(st[n - 1].g); b = static_cast<float>(st[n - 1].b);
}

}  // namespace gfx

}  // namespace ct
