#ifndef DISPLAY_BASICS_H
#define DISPLAY_BASICS_H

// What every panel shares: the hues as RGB565, and the cell of a character
// of the library's size-1 font. Defined once here, so that the host headers
// that lay out a screen (BoardMap.h, KeyGeometry.h, ConsoleFit.h ...) and
// ConsoleStyle.h's inks, which needs the M1Shield, take the same values.
// The mirror's own cell is MirrorView.h's.
//
// No Arduino dependency.

#include <stdint.h>

namespace DisplayBasics {

constexpr uint16_t BLACK = 0x0000;
constexpr uint16_t WHITE = 0xFFFF;
constexpr uint16_t RED = 0xF800;
constexpr uint16_t GREEN = 0x07E0;
constexpr uint16_t YELLOW = 0xFFE0;
constexpr uint16_t CYAN = 0x07FF;
constexpr uint16_t MAGENTA = 0xF81F;
constexpr uint16_t GREY = 0x8410;

// A character of the size-1 font, in pixels.
const uint8_t FONT_WIDTH = 6;
const uint8_t FONT_HEIGHT = 8;

}  // namespace DisplayBasics

#endif  // DISPLAY_BASICS_H
