#include "./QrDraw.h"

#include <M1Shield.h>

#include "../../ConsoleStyle.h"
#include "../../FlashData.h"
#include "../../QrPicture.h"

namespace QrDraw {

namespace {

bool qrDark(const uint8_t* bits, bool inFlash, uint16_t index) {
  const uint8_t byte = inFlash ? pgm_read_byte(bits + (index >> 3)) : bits[index >> 3];
  return (byte >> (7 - (index & 7))) & 1;
}

}  // namespace

void code(const uint8_t* bits, bool inFlash, uint8_t modules, int16_t x, int16_t y,
          uint8_t module) {
  Adafruit_GFX& gfx = M1Shield.getGFX();
  const uint16_t white = M1Shield.convertColor(Ink::WHITE);
  const uint16_t black = M1Shield.convertColor(Ink::BLACK);
  const int16_t side = (int16_t)((modules + 2 * QrPicture::QUIET) * module);
  const int16_t left = (int16_t)(x + QrPicture::QUIET * module);
  const int16_t top = (int16_t)(y + QrPicture::QUIET * module);
  gfx.startWrite();
  gfx.fillRect(x, y, side, side, white);
  for (uint8_t row = 0; row < modules; row++) {
    uint8_t column = 0;
    while (column < modules) {
      if (!qrDark(bits, inFlash, (uint16_t)((uint16_t)row * modules + column))) {
        column++;
        continue;
      }
      const uint8_t first = column;
      while (column < modules &&
             qrDark(bits, inFlash, (uint16_t)((uint16_t)row * modules + column))) {
        column++;
      }
      gfx.fillRect((int16_t)(left + first * module), (int16_t)(top + row * module),
                   (int16_t)((column - first) * module), module, black);
    }
  }
  gfx.endWrite();
}

}  // namespace QrDraw
