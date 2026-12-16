// Where a screen's notices reach the operator (M1TestHarness/Notices.h), on
// every panel the firmware is built for, with the bands the pinned library
// draws a notification in (test/support/Panels.h).
//
// Up to 1.7.0 the library drew no notification on a panel 128 pixels high or
// lower, and the harness sent none there. Library 2.2.1 draws one in a band
// over the content's last line: a menu - and the keyboard tester and the
// oscilloscope - send theirs on every panel now, while a console and the
// Screen Mirror, whose text the band would hide, still say theirs in a line.
//
// And how many hints a footer shows (conventions 2.4): Diagnosis's footer had
// four at most on every panel, "RT:Again?" among them while a held-line
// question waited - 9 characters where four hints spread hold 8 on a
// 240-pixel panel - and no fifth where the panel had the room for one.
#include <stdint.h>
#include <string.h>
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

// "Hold M:Stop" reaches every panel while a run holds the bus: in the footer
// where the library draws one, in the title where it does not - and there
// the header shows a title of the 13 characters rule 17 allows whole. Up to
// 1.7.0 it was the footer's alone, and the panels without one said it in an
// introduction that the run's first page cleared.
void test_the_footer_or_else_the_title_says_how_to_stop_a_run() {
  for (uint8_t p = 0; p < Panels::COUNT; p++) {
    const Panels::Panel& panel = Panels::ALL[p];
    const bool footer = Panels::chromeOf(panel).footerHeight > 0;
    TEST_ASSERT_EQUAL_MESSAGE(footer, Notices::footerShown(Panels::isSmall(panel)), panel.name);
    if (!footer) {
      TEST_ASSERT_TRUE_MESSAGE(Panels::headerChars(panel) >= 13, panel.name);
    }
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

// "RT:Again?", the hint a held-line question shows (Texts.cpp, Hint::again()).
const uint8_t AGAIN_HINT = (uint8_t)strlen("RT:Again?");

// The limits of conventions 2.4 are what a footer spreads evenly on the
// narrowest panel that has one, 240 pixels: 8, 10 and 13 characters for
// four, three and two hints; a fifth of 8 fits from FIFTH_HINT_WIDTH on.
void test_the_hint_limits_are_what_a_footer_spreads() {
  bool narrowest = false;
  for (uint8_t p = 0; p < Panels::COUNT; p++) {
    const Panels::Panel& panel = Panels::ALL[p];
    if (Panels::chromeOf(panel).footerHeight == 0) {
      continue;
    }
    for (uint8_t count = 2; count <= Notices::mostHints(panel.width, false); count++) {
      TEST_ASSERT_LESS_OR_EQUAL_UINT16_MESSAGE(Panels::footerHintChars(panel, count),
                                               Notices::hintLimit(count), panel.name);
    }
    narrowest = narrowest || panel.width < Notices::FIFTH_HINT_WIDTH;
  }
  TEST_ASSERT_TRUE(narrowest);
  const Panels::Panel& narrow = Panels::ALL[Panels::ST7789_240x240];
  TEST_ASSERT_EQUAL_UINT16(8, Panels::footerHintChars(narrow, 4));
  TEST_ASSERT_EQUAL_UINT16(10, Panels::footerHintChars(narrow, 3));
  TEST_ASSERT_EQUAL_UINT16(13, Panels::footerHintChars(narrow, 2));
  // A fifth hint there would hold 6.
  TEST_ASSERT_LESS_THAN_UINT16(8, Panels::footerHintChars(narrow, 5));
}

// Diagnosis's footer (DiagnosisConsole::_showFooter()): up to six hints, the
// most needed first, none longer than 8 but "RT:Again?". On every panel with
// a footer what it shows is spread whole, and as many as fit are shown.
void test_a_footer_shows_what_it_spreads_whole() {
  for (uint8_t p = 0; p < Panels::COUNT; p++) {
    const Panels::Panel& panel = Panels::ALL[p];
    if (Panels::chromeOf(panel).footerHeight == 0) {
      continue;
    }
    for (uint8_t count = 1; count <= 6; count++) {
      for (uint8_t asking = 0; asking < 2; asking++) {
        const uint8_t shown = Notices::hintsShown(count, panel.width, asking != 0);
        const uint8_t longest = asking != 0 ? AGAIN_HINT : 8;
        TEST_ASSERT_TRUE_MESSAGE(shown >= 1 && shown <= count, panel.name);
        TEST_ASSERT_LESS_OR_EQUAL_UINT16_MESSAGE(Panels::footerHintChars(panel, shown), longest,
                                                 panel.name);
        // Not one fewer than the limits allow: one more would be a fifth
        // where it has no room, a sixth, or longer than its limit.
        if (shown < count) {
          const uint8_t more = (uint8_t)(shown + 1);
          TEST_ASSERT_TRUE_MESSAGE(more > 5 ||
                                       (more == 5 && panel.width < Notices::FIFTH_HINT_WIDTH) ||
                                       Notices::hintLimit(more) < longest,
                                   panel.name);
        }
      }
    }
  }
}

// A fifth hint where the panel is at least 320 pixels wide - Diagnosis's
// DN:Parts beside M:Back, LT:Clear, RT:Next and SEL:Swap - and three while
// RT:Again? stands among them.
void test_a_fifth_hint_where_it_fits_and_three_while_asking() {
  TEST_ASSERT_EQUAL_UINT8(5, Notices::hintsShown(6, 480, false));
  TEST_ASSERT_EQUAL_UINT8(5, Notices::hintsShown(5, 320, false));
  TEST_ASSERT_EQUAL_UINT8(4, Notices::hintsShown(5, 240, false));
  TEST_ASSERT_EQUAL_UINT8(3, Notices::hintsShown(5, 480, true));
  TEST_ASSERT_EQUAL_UINT8(3, Notices::hintsShown(4, 240, true));
  TEST_ASSERT_EQUAL_UINT8(2, Notices::hintsShown(2, 240, true));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_menu_notifies_on_every_panel);
  RUN_TEST(test_a_console_notifies_where_the_panel_has_a_footer);
  RUN_TEST(test_the_footer_or_else_the_title_says_how_to_stop_a_run);
  RUN_TEST(test_a_notification_shows_its_text_whole_on_every_panel);
  RUN_TEST(test_the_hint_limits_are_what_a_footer_spreads);
  RUN_TEST(test_a_footer_shows_what_it_spreads_whole);
  RUN_TEST(test_a_fifth_hint_where_it_fits_and_three_while_asking);
  return UNITY_END();
}
