// ControlMeta.h - what every owner-drawn child window needs to know to draw itself
#ifndef CORETEMP_CONTROLMETA_H
#define CORETEMP_CONTROLMETA_H

#include "Platform.h"

#include <cstdint>

namespace coretemp {

// Vereiste 37: 37. 2 useful unsigned chars or other better usage of memory efficient type
// Kind, Page en Hue hebben maar enkele waarden en zijn daarom std::uint8_t (1 byte) in plaats van
// een int (4 bytes). ControlMeta stopt soort, uitlijning en pagina samen in één LONG_PTR die in
// GWLP_USERDATA van elk venstertje staat.
enum class Kind : std::uint8_t { Text, Label, Value, Head, Orb, BarBlue, BarGreen, TabButton };
enum class Page : std::uint8_t { All = 0, Dash = 1, Clean = 2, Opt = 3, Proc = 4 };
enum class Hue  : std::uint8_t { Blue = 0, Green = 1, Amber = 2, Red = 3 };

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

}  // namespace coretemp

#endif  // CORETEMP_CONTROLMETA_H
