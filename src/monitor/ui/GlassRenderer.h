#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// GlassRenderer.h - Draws the glass background, group frames and all owner-drawn controls.

#include "core/Platform.h"
#include "core/Constants.h"
#include "ui/GfxMath.h"
#include "ui/Surface.h"
#include "ui/ControlMeta.h"
#include "ui/Theme.h"

namespace ct {

/* ======================================================================
 *  GlassRenderer: draws the glass background, group frames and all
 *  owner-drawn controls (cells, orbs, bars, glossy buttons, combo boxes).
 * ====================================================================== */
class GlassRenderer {
public:
    struct Group {
        int x, y, w, h;
        std::wstring title;
        Page page;
    };

    void setFont(HFONT f) { font_ = f; }
    void setTheme(int t) { theme_ = (t < 0 || t >= NTHEMES) ? 0 : t; }
    void setPage(Page p) { page_ = p; }
    Page page() const { return page_; }
    const Theme& theme() const { return kThemes[static_cast<size_t>(theme_)]; }

    void addGroup(int x, int y, int w, int h, const std::wstring& title, Page page)
    {
        groups_.push_back({ x, y, w, h, title.substr(0, 47), page });
    }

    /* forces the glass background to be rendered again */
    void invalidateBackground() { bg_.release(); }

    void ensureBackground(HWND parent)
    {
        RECT rc;
        GetClientRect(parent, &rc);
        if (rc.right < 1 || rc.bottom < 1) return;
        if (bg_.valid() && bg_.width() == rc.right && bg_.height() == rc.bottom) return;
        HDC dc = GetDC(parent);
        buildBackground(dc, rc.right, rc.bottom);
        ReleaseDC(parent, dc);
    }

    void paintBackground(HDC dc, const RECT& r)
    {
        if (!bg_.valid()) return;
        BitBlt(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, bg_.dc(), r.left, r.top, SRCCOPY);
    }

    void drawCell(const DRAWITEMSTRUCT& di)
    {
        HWND hw = di.hwndItem, parent = GetParent(hw);
        const int w = di.rcItem.right - di.rcItem.left, h = di.rcItem.bottom - di.rcItem.top;
        if (w < 2 || h < 2) return;

        const int id = GetDlgCtrlID(hw);
        const ControlMeta meta = ControlMeta::unpack(GetWindowLongPtrW(hw, GWLP_USERDATA));
        wchar_t txt[128] = {};
        GetWindowTextW(hw, txt, 128);

        RECT wr;
        GetWindowRect(hw, &wr);
        MapWindowPoints(nullptr, parent, reinterpret_cast<POINT*>(&wr), 2);
        ensureBackground(parent);

        Surface s;
        if (!s.create(di.hDC, w, h, font_)) return;
        sliceBackground(s, wr.left, wr.top);
        const Theme& T = theme();

        /* navigation tab buttons */
        if (id >= cmd::TabDash && id <= cmd::TabProc) {
            const bool active = (id - cmd::TabDash) + 1 == static_cast<int>(page_);
            glossy(s, 5.0f);
            if (active) {
                for (int y = 0; y < h; ++y) {
                    for (int x = 0; x < w; ++x) {
                        float sd = gfx::roundedRectSd(x + 0.5f, y + 0.5f, static_cast<float>(w), static_cast<float>(h), 5.0f);
                        float ring = gfx::clampf(1.0f - std::fabs(sd + 0.5f), 0, 1);
                        if (ring > 0) s.put(x, y, T.glow[0], T.glow[1], T.glow[2], ring * 0.95f);
                    }
                }
            }
            RECT tr = { 4, 0, w - 4, h };
            drawShadowText(s, txt, tr, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_CENTER,
                           RGB(0, 28, 48), active ? T.tabOn : T.tabOff);
            BitBlt(di.hDC, 0, 0, w, h, s.dc(), 0, 0, SRCCOPY);
            return;
        }

        /* action push buttons */
        if (di.CtlType == ODT_BUTTON || meta.kind == Kind::Head) {
            glossy(s, 5.0f);
            RECT tr = { 4, 0, w - 4, h };
            drawShadowText(s, txt, tr, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_CENTER,
                           RGB(0, 28, 48), RGB(255, 255, 255));
            BitBlt(di.hDC, 0, 0, w, h, s.dc(), 0, 0, SRCCOPY);
            return;
        }

        /* standard static cells */
        float pct = -1.0f;
        if ((meta.kind == Kind::Orb || meta.kind == Kind::BarBlue || meta.kind == Kind::BarGreen) &&
            txt[0] >= L'0' && txt[0] <= L'9')
            pct = static_cast<float>(wcstod(txt, nullptr));

        RECT tr = { 4, 0, w - 2, h };
        UINT fmt = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | (meta.center ? DT_CENTER : DT_LEFT);
        COLORREF col = RGB(255, 255, 255);

        switch (meta.kind) {
        case Kind::Text:
            col = T.txt; tr.left = 0; tr.right = w;
            if (!meta.vcenter) fmt = DT_WORDBREAK | DT_NOPREFIX | DT_LEFT | DT_TOP;
            break;
        case Kind::Label:
        case Kind::Value:
            darkCell(s);
            break;
        case Kind::Orb:
            darkCell(s);
            if (pct >= 0) {
                float R = (static_cast<float>(h) - 4.0f) * 0.5f;
                float level = 0.24f + 0.70f * gfx::clampf(pct / 100.0f, 0, 1);
                drawOrb(s, 3.0f + R, static_cast<float>(h) * 0.5f, R, level,
                        pct >= 90 ? Hue::Red : (pct >= 75 ? Hue::Amber : Hue::Blue));
                tr.left = static_cast<LONG>(3.0f + 2.0f * R + 3.0f);
            }
            break;
        case Kind::BarBlue:
        case Kind::BarGreen:
            darkCell(s);
            if (pct >= 0) drawBar(s, pct, meta.kind == Kind::BarGreen);
            break;
        default:
            break;
        }

        if (meta.kind == Kind::BarBlue || meta.kind == Kind::BarGreen) {
            RECT sr = tr;
            OffsetRect(&sr, 1, 1);
            SetTextColor(s.dc(), RGB(0, 28, 48));
            DrawTextW(s.dc(), txt, -1, &sr, fmt);
        }
        SetTextColor(s.dc(), col);
        DrawTextW(s.dc(), txt, -1, &tr, fmt);
        BitBlt(di.hDC, 0, 0, w, h, s.dc(), 0, 0, SRCCOPY);
    }

    void paintCombo(HWND hw, HDC dc, int w, int h)
    {
        Surface s;
        if (!s.create(dc, w, h, font_)) return;
        HWND parent = GetParent(hw);
        RECT wr;
        GetWindowRect(hw, &wr);
        MapWindowPoints(nullptr, parent, reinterpret_cast<POINT*>(&wr), 2);
        ensureBackground(parent);
        sliceBackground(s, wr.left, wr.top);
        glossy(s, 5.0f);

        const float cx = static_cast<float>(w) - 14.0f, cy = static_cast<float>(h) * 0.5f;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                float px = x + 0.5f, py = y + 0.5f;
                float d = std::min(gfx::segmentDistance(px, py, cx - 4, cy - 2, cx, cy + 2),
                                   gfx::segmentDistance(px, py, cx, cy + 2, cx + 4, cy - 2));
                s.put(x, y, 255, 255, 255, gfx::clampf(1.0f - (d - 0.6f), 0, 1) * 0.95f);
            }
        }
        wchar_t t[128] = {};
        int sel = static_cast<int>(SendMessageW(hw, CB_GETCURSEL, 0, 0));
        if (sel >= 0 && SendMessageW(hw, CB_GETLBTEXTLEN, static_cast<WPARAM>(sel), 0) < 127)
            SendMessageW(hw, CB_GETLBTEXT, static_cast<WPARAM>(sel), reinterpret_cast<LPARAM>(t));
        RECT tr = { 8, 0, w - 24, h };
        drawShadowText(s, t, tr, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_LEFT, RGB(0, 28, 48), RGB(255, 255, 255));
        BitBlt(dc, 0, 0, w, h, s.dc(), 0, 0, SRCCOPY);
    }

private:
    static void drawShadowText(Surface& s, const wchar_t* txt, RECT tr, UINT fmt, COLORREF shadow, COLORREF color)
    {
        RECT sr = tr;
        OffsetRect(&sr, 1, 1);
        SetTextColor(s.dc(), shadow);
        DrawTextW(s.dc(), txt, -1, &sr, fmt);
        SetTextColor(s.dc(), color);
        DrawTextW(s.dc(), txt, -1, &tr, fmt);
    }

    void buildBackground(HDC ref, int W, int H)
    {
        bg_.release();
        if (!bg_.create(ref, W, H, font_)) return;

        const Theme& T = theme();
        const float fW = static_cast<float>(W), fH = static_cast<float>(H);

        for (int y = 0; y < H; ++y) {
            float ty = static_cast<float>(y) / fH;
            float r0 = gfx::lerpf(T.bg0[0], T.bg1[0], ty), g0 = gfx::lerpf(T.bg0[1], T.bg1[1], ty), b0 = gfx::lerpf(T.bg0[2], T.bg1[2], ty);
            for (int x = 0; x < W; ++x) {
                float dx = (static_cast<float>(x) - fW * 0.22f) * 0.55f, dy = static_cast<float>(y) + 40.0f;
                float k = gfx::clampf(1.0f - std::sqrt(dx * dx + dy * dy) / 520.0f, 0, 1);
                k = k * k * 16.0f;
                float u = (static_cast<float>(x) - static_cast<float>(y) * 0.9f) / fW;
                float sh = gfx::clampf(1.0f - std::fabs(u - 0.55f) / 0.18f, 0, 1) *
                           gfx::clampf(1.0f - static_cast<float>(y) / (fH * 0.8f), 0, 1) * 6.0f;
                float r = r0 + k + sh, g = g0 + k * 1.1f + sh, b = b0 + k * 1.2f + sh;
                bg_.at(x, y) = (static_cast<std::uint32_t>(gfx::clampf(r, 0, 255)) << 16) |
                               (static_cast<std::uint32_t>(gfx::clampf(g, 0, 255)) << 8) |
                                static_cast<std::uint32_t>(gfx::clampf(b, 0, 255));
            }
        }

        for (const Group& q : groups_) {
            if (q.page != Page::All && q.page != page_) continue;
            SIZE sz = { 0, 15 };
            GetTextExtentPoint32W(bg_.dc(), q.title.c_str(), static_cast<int>(q.title.size()), &sz);
            const float fx = static_cast<float>(q.x), fy = static_cast<float>(q.y) + sz.cy * 0.5f;
            const float fw = static_cast<float>(q.w), fh = static_cast<float>(q.h) - sz.cy * 0.5f;
            const int tx0 = q.x + 6, tx1 = q.x + 10 + sz.cx + 3, ty1 = q.y + sz.cy;
            int x0 = q.x - 1, x1 = q.x + q.w + 1, y0 = static_cast<int>(fy) - 1, y1 = q.y + q.h + 1;
            x0 = std::max(x0, 0); y0 = std::max(y0, 0); x1 = std::min(x1, W); y1 = std::min(y1, H);
            for (int y = y0; y < y1; ++y) {
                for (int x = x0; x < x1; ++x) {
                    float sd   = gfx::roundedRectSd(x + 0.5f - fx, y + 0.5f - fy, fw, fh, 6.0f);
                    float cin  = gfx::coverage(sd);
                    float ring = gfx::clampf(1.0f - std::fabs(sd + 0.5f), 0, 1);
                    if (x >= tx0 && x < tx1 && y < ty1) ring = 0;   // gap for the title
                    if (cin > 0) {
                        float glow = gfx::clampf(1.0f + sd / 7.0f, 0, 1);
                        bg_.put(x, y, T.fill[0], T.fill[1], T.fill[2], 0.88f * cin);
                        bg_.put(x, y, T.border[0], T.border[1], T.border[2], glow * glow * 0.35f * cin);
                    }
                    if (ring > 0) bg_.put(x, y, T.border[0], T.border[1], T.border[2], ring * 0.95f);
                }
            }
        }
        GdiFlush();
        SetTextColor(bg_.dc(), T.title);
        for (const Group& q : groups_) {
            if (q.page != Page::All && q.page != page_) continue;
            TextOutW(bg_.dc(), q.x + 10, q.y, q.title.c_str(), static_cast<int>(q.title.size()));
        }
        GdiFlush();
    }

    /* copies the part of the background that lies behind a control */
    void sliceBackground(Surface& s, int ox, int oy) const
    {
        if (!bg_.valid()) return;
        for (int y = 0; y < s.height(); ++y) {
            int by = oy + y;
            if (by < 0 || by >= bg_.height()) continue;
            for (int x = 0; x < s.width(); ++x) {
                int bx = ox + x;
                if (bx < 0 || bx >= bg_.width()) continue;
                s.at(x, y) = bg_.at(bx, by);
            }
        }
    }

    static void darkCell(Surface& s)
    {
        for (int y = 0; y < s.height(); ++y) {
            float t = static_cast<float>(y) / static_cast<float>(s.height());
            for (int x = 0; x < s.width(); ++x) {
                float c = gfx::coverage(gfx::roundedRectSd(x + 0.5f, y + 0.5f, static_cast<float>(s.width()), static_cast<float>(s.height()), 2.5f));
                s.put(x, y, gfx::lerpf(4, 9, t), gfx::lerpf(12, 20, t), gfx::lerpf(18, 28, t), c);
            }
        }
    }

    void glossy(Surface& s, float rad) const
    {
        static const float stopPos[6] = { 0.00f, 0.14f, 0.46f, 0.54f, 0.80f, 1.00f };
        gfx::Stop stops[6];
        const Theme& T = theme();
        for (int i = 0; i < 6; ++i) stops[i] = { stopPos[i], T.gl[i][0], T.gl[i][1], T.gl[i][2] };

        for (int y = 0; y < s.height(); ++y) {
            for (int x = 0; x < s.width(); ++x) {
                float sd = gfx::roundedRectSd(x + 0.5f, y + 0.5f, static_cast<float>(s.width()), static_cast<float>(s.height()), rad);
                float c = gfx::coverage(sd);
                if (c <= 0) continue;
                float r, g, b;
                gfx::gradientAt(stops, 6, (y + 0.5f) / static_cast<float>(s.height()), r, g, b);
                float ring = gfx::clampf(1.0f - std::fabs(sd + 0.5f), 0, 1) * 0.75f;
                r = gfx::lerpf(r, 220, ring); g = gfx::lerpf(g, 230, ring); b = gfx::lerpf(b, 240, ring);
                s.put(x, y, r, g, b, c);
            }
        }
    }

    static void drawOrb(Surface& s, float cx, float cy, float R, float level, Hue hue)
    {
        static const int liquid[4][2][3] = {
            { {  36, 124, 196 }, { 125, 208, 238 } }, { {  30, 146,  52 }, { 150, 250, 165 } },
            { { 196, 136,  16 }, { 255, 218, 120 } }, { { 184,  36,  36 }, { 255, 138, 112 } } };
        const auto& lq = liquid[static_cast<int>(hue)];
        const int x0 = static_cast<int>(std::floor(cx - R - 1)), x1 = static_cast<int>(std::ceil(cx + R + 1));
        const int y0 = static_cast<int>(std::floor(cy - R - 1)), y1 = static_cast<int>(std::ceil(cy + R + 1));
        const float vs = 1.0f - level;

        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
                float d = std::sqrt(dx * dx + dy * dy);
                float cov = gfx::clampf(R + 0.5f - d, 0, 1);
                if (cov <= 0) continue;
                float v = gfx::clampf((dy / R + 1.0f) * 0.5f, 0, 1);
                float r = gfx::lerpf(46, 12, v), g = gfx::lerpf(72, 36, v), b = gfx::lerpf(104, 66, v);
                float amount = gfx::clampf((v - vs) * 2.0f * R + 0.5f, 0, 1);
                if (amount > 0) {
                    float tt = gfx::clampf((v - vs) / (1.0f - vs + 1e-4f), 0, 1);
                    float lr = gfx::lerpf(static_cast<float>(lq[0][0]), static_cast<float>(lq[1][0]), tt);
                    float lg = gfx::lerpf(static_cast<float>(lq[0][1]), static_cast<float>(lq[1][1]), tt);
                    float lb = gfx::lerpf(static_cast<float>(lq[0][2]), static_cast<float>(lq[1][2]), tt);
                    r = gfx::lerpf(r, lr, amount * 0.96f); g = gfx::lerpf(g, lg, amount * 0.96f); b = gfx::lerpf(b, lb, amount * 0.96f);
                }
                s.put(x, y, r, g, b, cov);
            }
        }
    }

    static void drawBar(Surface& s, float pct, bool green)
    {
        static const gfx::Stop greenBar[] = { { 0.00f, 150, 205, 170 }, { 0.25f, 70, 150, 95 }, { 0.50f, 15, 120, 48 }, { 0.75f, 25, 140, 60 }, { 1.00f, 70, 170, 110 } };
        static const gfx::Stop blueBar[]  = { { 0.00f, 135, 174, 202 }, { 0.25f, 61, 134, 189 }, { 0.50f, 3, 92, 173 }, { 0.75f, 2, 105, 181 }, { 1.00f, 40, 141, 193 } };
        const float bw = static_cast<float>(s.width()) - 2.0f, bh = static_cast<float>(s.height()) - 2.0f;
        float fw = bw * gfx::clampf(pct, 0, 100) / 100.0f;
        if (pct < 0.5f) return;
        if (fw < 4.0f) fw = 4.0f;
        const float rad = std::min(bh * 0.5f, fw * 0.5f);
        for (int y = 0; y < static_cast<int>(bh); ++y) {
            for (int x = 0; x < static_cast<int>(std::ceil(fw)); ++x) {
                float sd = gfx::roundedRectSd(x + 0.5f, y + 0.5f, fw, bh, rad);
                float c = gfx::coverage(sd);
                if (c <= 0) continue;
                float r, g, b;
                gfx::gradientAt(green ? greenBar : blueBar, 5, (y + 0.5f) / bh, r, g, b);
                s.put(1 + x, 1 + y, r, g, b, c);
            }
        }
    }

    Surface bg_;
    HFONT   font_ = nullptr;
    int     theme_ = 0;
    Page    page_ = Page::Dash;
    std::vector<Group> groups_;
};

}  // namespace ct
