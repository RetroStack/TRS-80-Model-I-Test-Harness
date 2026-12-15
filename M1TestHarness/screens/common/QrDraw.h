#ifndef QR_DRAW_H
#define QR_DRAW_H

#include <stdint.h>

namespace QrDraw {

// Draws a QR symbol of `modules` a side, whose bits are row by row from the
// top left (1 dark) - in flash (inFlash) or in RAM - black on a white
// square with QrPicture::QUIET modules of quiet zone all round, the
// square's top left at x, y and `module` pixels a module. A run of dark
// modules in a row is one rectangle. Free functions, no class: a class with
// virtual functions would take static RAM the OLED images do not have.
void code(const uint8_t* bits, bool inFlash, uint8_t modules, int16_t x, int16_t y, uint8_t module);

}  // namespace QrDraw

#endif  // QR_DRAW_H
