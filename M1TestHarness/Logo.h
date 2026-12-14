#ifndef LOGO_H
#define LOGO_H

// The boot logo, 64x64 pixels in a palette of 14 colours indexed by 4 bits,
// run-length coded in flash (Logo.cpp).

#include <M1Shield.h>

// The boot logo on a display of the given size: on a navy background, in the
// middle, as large as a whole-number scale allows (LogoLayout.h).
void drawLogo(Adafruit_GFX& gfx, uint16_t width, uint16_t height);

#endif  // LOGO_H
