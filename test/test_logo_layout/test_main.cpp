// Where the boot logo is drawn and how large (M1TestHarness/LogoLayout.h).
//
// The logo is 64 x 64. It used to be stretched to the display: seven pixels
// wide and five high per source pixel on a 480 x 320 panel, with a strip of
// 32 pixels left over at the right. It is drawn with one whole-number scale
// for both directions, so that its pixels are square, and centred.
#include <stdint.h>
#include <unity.h>

#include "LogoLayout.h"

void setUp() {}
void tearDown() {}

void test_the_scale_is_what_fits_the_shorter_side() {
  TEST_ASSERT_EQUAL_UINT8(5, LogoLayout::scale(480, 320));  // ST7796
  TEST_ASSERT_EQUAL_UINT8(3, LogoLayout::scale(320, 240));  // ST7789, ILI9341
  TEST_ASSERT_EQUAL_UINT8(3, LogoLayout::scale(240, 240));
  TEST_ASSERT_EQUAL_UINT8(2, LogoLayout::scale(320, 170));
  TEST_ASSERT_EQUAL_UINT8(2, LogoLayout::scale(128, 160));  // ST7735
  TEST_ASSERT_EQUAL_UINT8(1, LogoLayout::scale(128, 64));   // the OLED panels
  TEST_ASSERT_EQUAL_UINT8(5, LogoLayout::scale(320, 480));  // portrait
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
  // 128 x 64 at scale 1.
  TEST_ASSERT_EQUAL_INT16(32, LogoLayout::origin(128, 1));
  TEST_ASSERT_EQUAL_INT16(0, LogoLayout::origin(64, 1));
  // An odd remainder: the extra pixel is at the far side.
  TEST_ASSERT_EQUAL_INT16(21, LogoLayout::origin(170, 2));
}

void test_the_logo_never_leaves_the_display() {
  const uint16_t sizes[][2] = {{480, 320}, {320, 240}, {240, 240}, {320, 170},
                               {128, 160}, {128, 64},  {320, 480}, {64, 64}};
  for (uint8_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
    const uint16_t width = sizes[i][0];
    const uint16_t height = sizes[i][1];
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
