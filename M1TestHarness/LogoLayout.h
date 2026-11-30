#ifndef LOGO_LAYOUT_H
#define LOGO_LAYOUT_H

// Where the boot logo goes on a display and how large it is drawn.
//
// One whole-number scale for both directions, the largest that fits, and the
// logo in the middle. A scale per direction fills more of the display but
// distorts the picture: on a 480 x 320 panel each source pixel was 7 wide
// and 5 high.
//
// No Arduino dependency: the host tests in test/test_logo_layout run this.

#include <stdint.h>

namespace LogoLayout {

// The logo is this many pixels wide and high (Logo.cpp).
const uint8_t SOURCE_SIZE = 64;

// Display pixels per logo pixel. At least 1: a display smaller than the logo
// shows its top left part.
inline uint8_t scale(uint16_t width, uint16_t height) {
  const uint16_t shorter = width < height ? width : height;
  const uint16_t fits = shorter / SOURCE_SIZE;
  if (fits == 0) {
    return 1;
  }
  return fits > 255 ? 255 : (uint8_t)fits;
}

// The first pixel of the logo along a side of the display that is `extent`
// pixels long: half of what the logo leaves free, and never off the display.
inline int16_t origin(uint16_t extent, uint8_t scale) {
  const uint16_t side = (uint16_t)(SOURCE_SIZE * scale);
  return extent > side ? (int16_t)((extent - side) / 2) : 0;
}

}  // namespace LogoLayout

#endif  // LOGO_LAYOUT_H
