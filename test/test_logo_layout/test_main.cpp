// Where the boot logo is drawn and how large (M1TestHarness/LogoLayout.h).
//
// The logo is 64 x 64. It used to be stretched to the display: seven pixels
// wide and five high per source pixel on a 480 x 320 panel, with a strip of
// 32 pixels left over at the right. It is drawn with one whole-number scale
// for both directions, so that its pixels are square, and centred on the
// whole panel (test/support/Panels.h).
#include <stdint.h>
#include <unity.h>

#include "LogoLayout.h"
#include "Panels.h"

void setUp() {}
void tearDown() {}

void test_the_scale_is_what_fits_the_shorter_side() {
  const uint8_t expected[Panels::COUNT] = {
      5,  // ST7796 480x320
      5,  // HX8357 320x480, portrait
      3,  // ST7789 320x240, ILI9341
      3,  // ST7789 240x240
      2,  // ST7789 320x170
      2,  // ST7735 160x128
      1,  // the OLED panels, 128x64
  };
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Panel& panel = Panels::ALL[i];
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(expected[i], LogoLayout::scale(panel.width, panel.height),
                                    panel.name);
  }
}

void test_a_display_smaller_than_the_logo_still_gets_it() {
  // Nothing the harness supports, but the scale is a divisor of nothing and
  // must not become 0.
  TEST_ASSERT_EQUAL_UINT8(1, LogoLayout::scale(48, 48));
  TEST_ASSERT_EQUAL_INT16(0, LogoLayout::origin(48, 1));
}

void test_the_logo_is_centred() {
  // 480 x 320 at scale 5: 320 pixels square, 80 free on each side.
  TEST_ASSERT_EQUAL_INT16(80, LogoLayout::origin(480, 5));
  TEST_ASSERT_EQUAL_INT16(0, LogoLayout::origin(320, 5));
  // 320 x 240 at scale 3: 192 pixels square.
  TEST_ASSERT_EQUAL_INT16(64, LogoLayout::origin(320, 3));
  TEST_ASSERT_EQUAL_INT16(24, LogoLayout::origin(240, 3));
  // 160 x 128 at scale 2: 128 pixels square.
  TEST_ASSERT_EQUAL_INT16(16, LogoLayout::origin(160, 2));
  TEST_ASSERT_EQUAL_INT16(0, LogoLayout::origin(128, 2));
  // 128 x 64 at scale 1.
  TEST_ASSERT_EQUAL_INT16(32, LogoLayout::origin(128, 1));
  TEST_ASSERT_EQUAL_INT16(0, LogoLayout::origin(64, 1));
  // An odd remainder: the extra pixel is at the far side.
  TEST_ASSERT_EQUAL_INT16(21, LogoLayout::origin(170, 2));
}

void test_the_logo_never_leaves_the_display() {
  // Every panel, and one the size of the logo.
  for (uint8_t i = 0; i <= Panels::COUNT; i++) {
    const uint16_t width = i < Panels::COUNT ? Panels::ALL[i].width : 64;
    const uint16_t height = i < Panels::COUNT ? Panels::ALL[i].height : 64;
    const uint8_t scale = LogoLayout::scale(width, height);
    const uint16_t side = (uint16_t)(LogoLayout::SOURCE_SIZE * scale);
    TEST_ASSERT_GREATER_OR_EQUAL_INT16(0, LogoLayout::origin(width, scale));
    TEST_ASSERT_GREATER_OR_EQUAL_INT16(0, LogoLayout::origin(height, scale));
    TEST_ASSERT_LESS_OR_EQUAL_UINT16(width, LogoLayout::origin(width, scale) + side);
    TEST_ASSERT_LESS_OR_EQUAL_UINT16(height, LogoLayout::origin(height, scale) + side);
    // The next larger scale would not fit.
    TEST_ASSERT_TRUE((uint16_t)(side + LogoLayout::SOURCE_SIZE) > width ||
                     (uint16_t)(side + LogoLayout::SOURCE_SIZE) > height);
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_scale_is_what_fits_the_shorter_side);
  RUN_TEST(test_a_display_smaller_than_the_logo_still_gets_it);
  RUN_TEST(test_the_logo_is_centred);
  RUN_TEST(test_the_logo_never_leaves_the_display);
  return UNITY_END();
}
