#pragma once

// Vereiste 13: correct protections (for header files)
// #pragma once makes this header safe to include from several translation units;
// every module includes exactly the headers it depends on.
// ControlMeta.h - Control metadata (kind / page / hue) packed into GWLP_USERDATA.

#include "core/Platform.h"

namespace ct {

/* ======================================================================
 *  Control metadata (stored in GWLP_USERDATA of every owner-drawn child)
 * ====================================================================== */
enum class Kind : int { Text, Label, Value, Head, Orb, BarBlue, BarGreen, TabButton };
enum class Page : int { All = 0, Dash = 1, Clean = 2, Opt = 3, Proc = 4 };
enum class Hue  : int { Blue = 0, Green = 1, Amber = 2, Red = 3 };

struct ControlMeta {
    Kind kind = Kind::Text;
    bool center = false;      // horizontally centred text
    bool vcenter = false;     // vertically centred text
    Page page = Page::All;

    LONG_PTR pack() const
    {
        return static_cast<LONG_PTR>(kind) | (center ? 0x100 : 0) | (vcenter ? 0x200 : 0) |
               (static_cast<LONG_PTR>(page) & 0xFF) << 16;
    }
    static ControlMeta unpack(LONG_PTR m)
    {
        ControlMeta c;
        c.kind = static_cast<Kind>(m & 0xFF);
        c.center = ((m >> 8) & 1) != 0;
        c.vcenter = ((m >> 9) & 1) != 0;
        c.page = static_cast<Page>((m >> 16) & 0xFF);
        return c;
    }
};

}  // namespace ct
