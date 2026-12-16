// Where a screen's notices reach the operator (M1TestHarness/Notices.h), on
// every panel the firmware is built for, with the bands the pinned library
// draws a notification in (test/support/Panels.h).
//
// Up to 1.7.0 the library drew no notification on a panel 128 pixels high or
// lower, and the harness sent none there. Library 2.2.1 draws one in a band
// over the content's last line: a menu - and the keyboard tester and the
// oscilloscope - send theirs on every panel now, while a console and the
// Screen Mirror, whose text the band would hide, still say theirs in a line.
#include <stdint.h>
#include <unity.h>

#include "Notices.h"
#include "Panels.h"

void setUp() {}
void tearDown() {}

// A menu's notice - Board Rev's "Rev A: press again", a test screen's
// "Screen blank" - goes out on every panel: the band covers a row that the
// menu draws again when it goes.
void test_a_menu_notifies_on_every_panel() {
  for (uint8_t p = 0; p < Panels::COUNT; p++) {
    const Panels::Panel& panel = Panels::ALL[p];
    TEST_ASSERT_TRUE_MESSAGE(Notices::notifies(Notices::Under::REDRAWN, Panels::isSmall(panel)),
                             panel.name);
  }
}

// A console's notice goes out where the panel has a footer for it, and
// nowhere else: on a panel without one the band would hide a line of text.
void test_a_console_notifies_where_the_panel_has_a_footer() {
  for (uint8_t p = 0; p < Panels::COUNT; p++) {
    const Panels::Panel& panel = Panels::ALL[p];
    const bool footer = Panels::chromeOf(panel).footerHeight > 0;
    TEST_ASSERT_EQUAL_MESSAGE(
        footer, Notices::notifies(Notices::Under::TEXT, Panels::isSmall(panel)), panel.name);
  }
}

// A notice of NOTIFICATION_CHARS characters - every notice of the harness is
// held to it (fitsNotification()) - is shown whole on every panel: 19 on the
// 240-pixel panel, the narrowest with a footer, 20 on the 128x64 ones, 26 on
// the 160 x 128 one.
void test_a_notification_shows_its_text_whole_on_every_panel() {
  uint16_t fewest = 0xFFFF;
  for (uint8_t p = 0; p < Panels::COUNT; p++) {
    const Panels::Panel& panel = Panels::ALL[p];
    const uint16_t chars = Panels::notificationChars(panel);
    TEST_ASSERT_TRUE_MESSAGE(NOTIFICATION_CHARS <= chars, panel.name);
    fewest = chars < fewest ? chars : fewest;
  }
  TEST_ASSERT_EQUAL_UINT16(NOTIFICATION_CHARS, fewest);
  TEST_ASSERT_EQUAL_UINT16(19, Panels::notificationChars(Panels::ALL[Panels::ST7789_240x240]));
  TEST_ASSERT_EQUAL_UINT16(20, Panels::notificationChars(Panels::ALL[Panels::OLED]));
  TEST_ASSERT_EQUAL_UINT16(26, Panels::notificationChars(Panels::ALL[Panels::ST7735]));
  // By its sizeof, its end included.
  TEST_ASSERT_TRUE(fitsNotification(sizeof("Show a screen first")));
  TEST_ASSERT_FALSE(fitsNotification(sizeof("Show a test screen first")));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_menu_notifies_on_every_panel);
  RUN_TEST(test_a_console_notifies_where_the_panel_has_a_footer);
  RUN_TEST(test_a_notification_shows_its_text_whole_on_every_panel);
  return UNITY_END();
}
