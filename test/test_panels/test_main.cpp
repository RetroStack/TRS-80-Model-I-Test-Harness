// The panels and their areas that the layout tests use (test/support/
// Panels.h), held to what the pinned library 2.2.1 draws on each panel.
#include <stdint.h>
#include <unity.h>

#include "Panels.h"

void setUp() {}
void tearDown() {}

namespace {

struct Expected {
  uint16_t top;  // of the content area
  uint16_t width;
  uint16_t height;
};

// By Panels::Index. A tall panel has a header of 34 rows, a short one (below
// 200) of 20 and a small one of 10; a footer of 20, a progress bar of 10 and
// three paddings of 2 where it is not small, a progress bar of 2 and nothing
// else where it is.
const Expected AREAS[Panels::COUNT] = {
    {36, 478, 250},  // ST7796 480x320: 320 - 34 - 20 - 10 - 6
    {36, 318, 410},  // HX8357 320x480: 480 - 70
    {36, 318, 170},  // ST7789 320x240, ILI9341: 240 - 70
    {36, 238, 170},  // ST7789 240x240
    {22, 318, 114},  // ST7789 320x170: 170 - 20 - 20 - 10 - 6
    {10, 158, 116},  // ST7735 160x128: 128 - 10 - 2
    {10, 126, 52},   // SSD1306, SH1106 128x64: 64 - 10 - 2
};

}  // namespace

void test_the_content_area_of_each_panel() {
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Area area = Panels::content(Panels::ALL[i]);
    const char* name = Panels::ALL[i].name;
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(1, area.left, name);
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(AREAS[i].top, area.top, name);
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(AREAS[i].width, area.width, name);
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(AREAS[i].height, area.height, name);
  }
}

// Small is 128 pixels or less either way: the ST7735 by its height, the OLEDs
// by both. Short is not small and below 200 pixels high: the 320x170 only.
void test_small_short_and_tall_panels() {
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Panel& panel = Panels::ALL[i];
    const bool small = i == Panels::ST7735 || i == Panels::OLED;
    const bool low = i == Panels::ST7789_320x170;
    const Panels::UIChrome chrome = Panels::chromeOf(panel);
    TEST_ASSERT_EQUAL_MESSAGE(small, Panels::isSmall(panel), panel.name);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(small ? 10 : (low ? 20 : 34), chrome.headerHeight, panel.name);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(small ? 1 : (low ? 2 : 3), chrome.headerTextSize, panel.name);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(small ? 0 : 20, chrome.footerHeight, panel.name);
  }
  // The rule's edges.
  TEST_ASSERT_TRUE(Panels::isSmallSize(129, 128));
  TEST_ASSERT_TRUE(Panels::isSmallSize(128, 129));
  TEST_ASSERT_FALSE(Panels::isSmallSize(129, 129));
}

// The band of the notifications: the footer where there is one, the last
// ten rows of the content area where there is none.
void test_the_overlay_band_of_each_panel() {
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Panel& panel = Panels::ALL[i];
    const Panels::Area area = Panels::content(panel);
    if (Panels::isSmall(panel)) {
      TEST_ASSERT_EQUAL_UINT16_MESSAGE(10, Panels::overlayHeight(panel), panel.name);
      TEST_ASSERT_EQUAL_UINT16_MESSAGE(area.top + area.height - 10, Panels::overlayTop(panel),
                                       panel.name);
    } else {
      TEST_ASSERT_EQUAL_UINT16_MESSAGE(20, Panels::overlayHeight(panel), panel.name);
      // Under the content area and a padding; over a padding and the bar.
      TEST_ASSERT_EQUAL_UINT16_MESSAGE(area.top + area.height + 2, Panels::overlayTop(panel),
                                       panel.name);
      TEST_ASSERT_EQUAL_UINT16_MESSAGE(panel.height - 10 - 2 - 20, Panels::overlayTop(panel),
                                       panel.name);
    }
  }
  TEST_ASSERT_EQUAL_UINT16(52, Panels::overlayTop(Panels::ALL[Panels::OLED]));
  TEST_ASSERT_EQUAL_UINT16(116, Panels::overlayTop(Panels::ALL[Panels::ST7735]));
}

// A 1-bit panel lights a colour from luminance 32 of 255 up: pure red (54),
// dark green (72) and dark gray (64) are lit, dark red (27) and black are
// not.
void test_a_one_bit_panel_lights_a_colour_from_luminance_32() {
  TEST_ASSERT_TRUE(Panels::monoLit(0xFFFF));
  TEST_ASSERT_TRUE(Panels::monoLit(0xF800));
  TEST_ASSERT_TRUE(Panels::monoLit(0x0320));
  TEST_ASSERT_TRUE(Panels::monoLit(0x4208));
  TEST_ASSERT_FALSE(Panels::monoLit(0x8000));
  TEST_ASSERT_FALSE(Panels::monoLit(0x0000));
  TEST_ASSERT_FALSE(Panels::monoLit(0x001F));  // pure blue: 18
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_content_area_of_each_panel);
  RUN_TEST(test_small_short_and_tall_panels);
  RUN_TEST(test_the_overlay_band_of_each_panel);
  RUN_TEST(test_a_one_bit_panel_lights_a_colour_from_luminance_32);
  return UNITY_END();
}
