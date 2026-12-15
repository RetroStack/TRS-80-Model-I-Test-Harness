// Paging.h against a stand-in for the library's console as 2.2.1 pages
// (ConsoleScreen.cpp of the TRS-80 Model I library, at the commit
// platformio.ini pins). On a panel without a footer a page that can wait
// ends above the band its prompt stands in (_updateLayout). A full page is
// kept until a line needs room on it; then it waits inside that print until
// it is turned (_handlePaging, _waitForPagingIfNeeded) or, in
// PAGING_AUTO_CLEAR, is cleared. cls() starts a fresh page and ends a wait,
// and switching to auto-clear turns a waiting page (setPagingMode).
#include <stdint.h>
#include <unity.h>

#include "Paging.h"
#include "Panels.h"

void setUp() {}
void tearDown() {}

namespace {

enum Mode { AUTO_CLEAR, WAIT_BUTTON };

// Text size 1: every console of the harness on the small panels.
const uint8_t LINE_HEIGHT = 8;

struct Console {
  uint16_t contentHeight;
  uint16_t footerHeight;
  uint16_t bandHeight;
  Mode mode = WAIT_BUTTON;
  uint8_t row = 0;  // lines on the page
  bool waiting = false;
  uint8_t clears = 0;
  uint8_t buttonWaits = 0;  // pages the operator turned with a button

  explicit Console(const Panels::Panel& panel)
      : contentHeight(Panels::content(panel).height),
        footerHeight(Panels::chromeOf(panel).footerHeight),
        bandHeight(Panels::overlayHeight(panel)) {}

  // The lines a page holds, as _updateLayout() and _getPageLines() count
  // them; a fresh page takes its first line whatever its height.
  uint8_t pageLines() const {
    uint16_t height = contentHeight;
    if (mode != AUTO_CLEAR && footerHeight == 0) {
      height = (uint16_t)(height > bandHeight ? height - bandHeight : 0);
    }
    const uint16_t lines = (uint16_t)(height / LINE_HEIGHT);
    return (uint8_t)(lines > 0 ? lines : 1);
  }

  bool isWaitingForPaging() const {
    return waiting;
  }
  void setPagingMode(Mode m) {
    if (m == mode) {
      return;
    }
    mode = m;
    if (waiting && m == AUTO_CLEAR) {
      cls();
    }
  }
  void cls() {
    clears++;
    row = 0;
    waiting = false;
  }
  // One line. On a full page it waits, inside this print, until the
  // operator presses a button and the page turns; in auto-clear the page is
  // cleared.
  void println() {
    if (row >= pageLines()) {
      if (mode == AUTO_CLEAR) {
        cls();
      } else {
        waiting = true;
        buttonWaits++;
        cls();
      }
    }
    row++;
  }
};

void fill(Console& console, uint8_t lines) {
  for (uint8_t i = 0; i < lines; i++) {
    console.println();
  }
}

const Panels::Panel& OLED = Panels::ALL[Panels::OLED];

}  // namespace

// 128x64: 52 rows of content, less the prompt's band of 10, hold five lines.
// The full page stays until the sixth line needs room; that print returns
// once the page has been turned.
void test_a_128x64_page_that_waits_holds_five_lines() {
  Console console(OLED);
  fill(console, 5);
  TEST_ASSERT_EQUAL_UINT8(0, console.buttonWaits);
  console.println();
  TEST_ASSERT_EQUAL_UINT8(1, console.buttonWaits);
  TEST_ASSERT_EQUAL_UINT8(1, console.row);
  TEST_ASSERT_FALSE(console.isWaitingForPaging());
}

// In auto-clear the band is not taken off: six lines, and the seventh
// clears the page without a wait.
void test_a_128x64_page_in_auto_clear_holds_six_lines() {
  Console console(OLED);
  Paging::autoClear(console, AUTO_CLEAR);
  fill(console, 6);
  TEST_ASSERT_EQUAL_UINT8(0, console.clears);
  console.println();
  TEST_ASSERT_EQUAL_UINT8(1, console.clears);
  TEST_ASSERT_EQUAL_UINT8(0, console.buttonWaits);
  TEST_ASSERT_EQUAL_UINT8(1, console.row);
}

// 160x128 (ST7735): 116 rows, thirteen lines waiting and fourteen in
// auto-clear.
void test_a_160x128_page_holds_thirteen_lines_waiting_and_fourteen_in_auto_clear() {
  Console console(Panels::ALL[Panels::ST7735]);
  TEST_ASSERT_EQUAL_UINT16(116, console.contentHeight);
  TEST_ASSERT_EQUAL_UINT8(13, console.pageLines());
  Paging::autoClear(console, AUTO_CLEAR);
  TEST_ASSERT_EQUAL_UINT8(14, console.pageLines());
}

// Where there is a footer the prompt stands in it, and a page that waits
// loses no line.
void test_a_panel_with_a_footer_loses_no_line_to_the_prompt() {
  Console console(Panels::ALL[Panels::ST7789_320x170]);
  const uint8_t waiting = console.pageLines();
  Paging::autoClear(console, AUTO_CLEAR);
  TEST_ASSERT_EQUAL_UINT8(waiting, console.pageLines());
}

// A page filled exactly, then auto-clear: it holds a line more and goes on,
// clearing as it fills, with no button asked for.
void test_auto_clear_after_a_page_filled_exactly_goes_on() {
  Console console(OLED);
  fill(console, 5);
  Paging::autoClear(console, AUTO_CLEAR);
  fill(console, 20);
  TEST_ASSERT_EQUAL_UINT8(0, console.buttonWaits);
  TEST_ASSERT_TRUE(AUTO_CLEAR == console.mode);
}

void test_auto_clear_on_a_page_not_full_leaves_it_on_screen() {
  Console console(Panels::ALL[Panels::ST7789_320x170]);
  fill(console, 5);
  Paging::autoClear(console, AUTO_CLEAR);
  TEST_ASSERT_EQUAL_UINT8(0, console.clears);
  TEST_ASSERT_EQUAL_UINT8(5, console.row);
  TEST_ASSERT_TRUE(AUTO_CLEAR == console.mode);
}

// A new page after a page filled exactly starts at once: cls() leaves
// nothing to wait for.
void test_a_new_page_after_a_page_filled_exactly_waits_for_nothing() {
  Console console(OLED);
  fill(console, 5);
  Paging::newPage(console);
  console.println();
  TEST_ASSERT_EQUAL_UINT8(0, console.buttonWaits);
  TEST_ASSERT_EQUAL_UINT8(1, console.row);
}

void test_a_new_page_is_cleared_once() {
  Console console(OLED);
  fill(console, 3);
  Paging::newPage(console);
  TEST_ASSERT_EQUAL_UINT8(1, console.clears);
  TEST_ASSERT_EQUAL_UINT8(0, console.row);
}

// Paging::pageLines(), which the small layouts are held to, counts as the
// stand-in does on every panel, waiting and in auto-clear.
void test_page_lines_follow_the_console_on_every_panel() {
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Panel& panel = Panels::ALL[i];
    Console console(panel);
    const uint16_t height = Panels::content(panel).height;
    const uint16_t footer = Panels::chromeOf(panel).footerHeight;
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(console.pageLines(), Paging::pageLines(height, footer, false),
                                     panel.name);
    Paging::autoClear(console, AUTO_CLEAR);
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(console.pageLines(), Paging::pageLines(height, footer, true),
                                     panel.name);
  }
  TEST_ASSERT_EQUAL_UINT16(5, Paging::pageLines(52, 0, false));
  TEST_ASSERT_EQUAL_UINT16(6, Paging::pageLines(52, 0, true));
  TEST_ASSERT_EQUAL_UINT16(13, Paging::pageLines(116, 0, false));
  TEST_ASSERT_EQUAL_UINT16(14, Paging::pageLines(116, 0, true));
}

// An area too low for a line still takes one, as a fresh page does.
void test_an_area_too_low_still_takes_a_line() {
  TEST_ASSERT_EQUAL_UINT16(1, Paging::pageLines(12, 0, false));
  TEST_ASSERT_EQUAL_UINT16(1, Paging::pageLines(4, 20, true));
  TEST_ASSERT_EQUAL_UINT16(1, Paging::pageLines(18, 0, false));
  TEST_ASSERT_EQUAL_UINT16(2, Paging::pageLines(26, 0, false));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_128x64_page_that_waits_holds_five_lines);
  RUN_TEST(test_a_128x64_page_in_auto_clear_holds_six_lines);
  RUN_TEST(test_a_160x128_page_holds_thirteen_lines_waiting_and_fourteen_in_auto_clear);
  RUN_TEST(test_a_panel_with_a_footer_loses_no_line_to_the_prompt);
  RUN_TEST(test_auto_clear_after_a_page_filled_exactly_goes_on);
  RUN_TEST(test_auto_clear_on_a_page_not_full_leaves_it_on_screen);
  RUN_TEST(test_a_new_page_after_a_page_filled_exactly_waits_for_nothing);
  RUN_TEST(test_a_new_page_is_cleared_once);
  RUN_TEST(test_page_lines_follow_the_console_on_every_panel);
  RUN_TEST(test_an_area_too_low_still_takes_a_line);
  return UNITY_END();
}
