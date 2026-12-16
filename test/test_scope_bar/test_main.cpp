// The oscilloscope's soft-key bar (ScopeBar.h): which cells each panel
// shows, the window that follows the highlight, the highlight's moves, and
// the pop-up's box, on every panel the firmware is built for, with the areas
// the pinned library lays out on it.
#include <stdint.h>
#include <unity.h>

#include "Panels.h"
#include "ScopeBar.h"

void setUp() {}
void tearDown() {}

namespace {

// The cells of the bar: Hold, Clear, Log and the generator's 15 settings.
const uint8_t CELLS = 18;

// What the bar shows on each panel, by Panels::Index.
const uint8_t CELLS_SHOWN[Panels::COUNT] = {
    6,  // 480 x 320: 478 wide
    4,  // 320 x 480: 318 wide
    4,  // 320 x 240
    3,  // 240 x 240
    4,  // 320 x 170
    2,  // 160 x 128
    1,  // 128 x 64
};

// The bar lies across the content area's width (test/support/Panels.h): in
// the footer where the panel has one, and on a small panel, shown on demand,
// in the band the library's notifications borrow from the bottom of the
// content area (SignalOscilloscope::_barTop()). A pop-up goes from the top of
// the content area down to the top of the bar.
uint16_t contentWidth(uint8_t panel) {
  return Panels::content(Panels::ALL[panel]).width;
}

uint16_t contentTop(uint8_t panel) {
  return Panels::content(Panels::ALL[panel]).top;
}

uint16_t barTop(uint8_t panel) {
  return Panels::overlayTop(Panels::ALL[panel]);
}

const uint32_t ALL = 0x3FFFF;  // every one of the 18 cells

}  // namespace

void test_each_panel_shows_as_many_cells_as_fit() {
  for (uint8_t p = 0; p < Panels::COUNT; p++) {
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(CELLS_SHOWN[p], ScopeBar::cellsShown(contentWidth(p), CELLS),
                                    Panels::ALL[p].name);
  }
  // Never more than there are, never none.
  TEST_ASSERT_EQUAL_UINT8(3, ScopeBar::cellsShown(478, 3));
  TEST_ASSERT_EQUAL_UINT8(1, ScopeBar::cellsShown(20, CELLS));
}

// The cells share the room between the marks, fill it, and each has room for
// the longest text a cell has, "Addr Multi1".
void test_the_cells_fill_the_bar_and_hold_their_texts() {
  for (uint8_t p = 0; p < Panels::COUNT; p++) {
    const char* name = Panels::ALL[p].name;
    const uint16_t width = contentWidth(p);
    const uint8_t shown = ScopeBar::cellsShown(width, CELLS);
    const uint16_t cell = ScopeBar::cellWidth(width, shown);
    TEST_ASSERT_TRUE_MESSAGE(ScopeBar::cellChars(cell) >= 11, name);
    const uint16_t lastEnd = (uint16_t)(ScopeBar::cellX(1, width, shown, 0, shown - 1) + cell);
    TEST_ASSERT_TRUE_MESSAGE(lastEnd <= 1 + width - ScopeBar::MARK_WIDTH, name);
    TEST_ASSERT_TRUE_MESSAGE(lastEnd + cell > 1 + width - ScopeBar::MARK_WIDTH,
                             name);  // no room for another
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(1 + ScopeBar::MARK_WIDTH,
                                     ScopeBar::cellX(1, width, shown, 0, 0), name);
  }
}

// Walking the highlight from one end to the other and back: it is always
// shown, the window moves by at most one cell a step and never past the
// last cell, and the marks say whether there are more.
void test_the_window_follows_the_highlight() {
  for (uint8_t p = 0; p < Panels::COUNT; p++) {
    const char* name = Panels::ALL[p].name;
    const uint8_t shown = ScopeBar::cellsShown(contentWidth(p), CELLS);
    uint8_t first = 0;
    for (int pass = 0; pass < 2; pass++) {
      for (int i = 0; i < CELLS; i++) {
        const uint8_t selected = (uint8_t)(pass == 0 ? i : CELLS - 1 - i);
        const uint8_t next = ScopeBar::firstShown(first, selected, shown, CELLS);
        TEST_ASSERT_TRUE_MESSAGE(selected >= next && selected < next + shown, name);
        TEST_ASSERT_TRUE_MESSAGE(next + shown <= CELLS, name);
        TEST_ASSERT_TRUE_MESSAGE(next + 1 >= first && first + 1 >= next, name);
        TEST_ASSERT_EQUAL_MESSAGE(next > 0, ScopeBar::moreBefore(next), name);
        TEST_ASSERT_EQUAL_MESSAGE(next + shown < CELLS, ScopeBar::moreAfter(next, shown, CELLS),
                                  name);
        first = next;
      }
    }
  }
  // All cells fit: the window never moves.
  TEST_ASSERT_EQUAL_UINT8(0, ScopeBar::firstShown(0, 2, 3, 3));
}

// LEFT and RIGHT go to the next cell that can be highlighted, past those
// that cannot, and stop at the ends.
void test_the_highlight_skips_greyed_cells_and_does_not_wrap() {
  // Without TEST* only Hold, Clear, Log, TEST*, WAIT* and INT* can be set.
  const uint32_t withoutBus =
      (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 16) | (1u << 17);
  TEST_ASSERT_EQUAL_UINT8(1, ScopeBar::step(withoutBus, CELLS, 0, true));
  TEST_ASSERT_EQUAL_UINT8(16, ScopeBar::step(withoutBus, CELLS, 3, true));
  TEST_ASSERT_EQUAL_UINT8(3, ScopeBar::step(withoutBus, CELLS, 16, false));
  TEST_ASSERT_EQUAL_UINT8(17, ScopeBar::step(withoutBus, CELLS, 17, true));  // the end
  TEST_ASSERT_EQUAL_UINT8(0, ScopeBar::step(withoutBus, CELLS, 0, false));   // the start
  TEST_ASSERT_EQUAL_UINT8(5, ScopeBar::step(ALL, CELLS, 4, true));
  // A target that keeps the generator out: Hold, Clear and Log only.
  const uint32_t scopeOnly = 0x7;
  TEST_ASSERT_EQUAL_UINT8(2, ScopeBar::step(scopeOnly, CELLS, 2, true));
}

void test_a_greyed_highlight_settles_on_a_cell_that_is_not() {
  const uint32_t withoutBus =
      (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 16) | (1u << 17);
  TEST_ASSERT_EQUAL_UINT8(16, ScopeBar::settle(withoutBus, CELLS, 16));  // still there
  TEST_ASSERT_EQUAL_UINT8(3, ScopeBar::settle(withoutBus, CELLS, 9));    // back to TEST*
  TEST_ASSERT_EQUAL_UINT8(2, ScopeBar::settle(0x7, CELLS, 3));
  TEST_ASSERT_EQUAL_UINT8(1, ScopeBar::settle(0x2, CELLS, 0));  // forward when nothing is before
  TEST_ASSERT_EQUAL_UINT8(17, ScopeBar::settle(ALL, CELLS, 40));
}

// Every pop-up the bar can open, from every cell, on every panel: the box
// lies in the content area above the bar, shows at least one option and at
// most all of them, all of them where they fit, and its rows lie in it.
void test_a_pop_up_stays_in_the_content_area_above_the_bar() {
  for (uint8_t p = 0; p < Panels::COUNT; p++) {
    const char* name = Panels::ALL[p].name;
    const uint16_t width = contentWidth(p);
    const uint16_t top = contentTop(p);
    const uint16_t bottom = barTop(p);
    const uint8_t shown = ScopeBar::cellsShown(width, CELLS);
    for (uint8_t cell = 0; cell < shown; cell++) {
      const uint16_t anchor = ScopeBar::cellX(1, width, shown, 0, cell);
      for (uint8_t options = 2; options <= 12; options++) {
        for (uint8_t longest = 1; longest <= 6; longest++) {
          const ScopeBar::Box box =
              ScopeBar::popUp(1, top, width, bottom, anchor, options, longest);
          TEST_ASSERT_TRUE_MESSAGE(box.x >= 1, name);
          TEST_ASSERT_TRUE_MESSAGE(box.x + box.width <= 1 + width, name);
          TEST_ASSERT_TRUE_MESSAGE(box.y >= top, name);
          TEST_ASSERT_TRUE_MESSAGE(box.y + box.height <= bottom, name);
          TEST_ASSERT_TRUE_MESSAGE(box.rows >= 1 && box.rows <= options, name);
          const uint16_t edges = 2 * (ScopeBar::FRAME + ScopeBar::PADDING);
          TEST_ASSERT_EQUAL_UINT16_MESSAGE(box.rows * ScopeBar::ROW_HEIGHT + edges, box.height,
                                           name);
          if ((uint16_t)(options * ScopeBar::ROW_HEIGHT + edges) <= (uint16_t)(bottom - top)) {
            TEST_ASSERT_EQUAL_UINT8_MESSAGE(options, box.rows, name);
          }
          const uint16_t lastRow = ScopeBar::rowY(box, (uint8_t)(box.rows - 1));
          TEST_ASSERT_TRUE_MESSAGE(lastRow + ScopeBar::ROW_HEIGHT <= box.y + box.height, name);
        }
      }
    }
  }
}

// The small panels show part of a long list, and the larger ones all of it:
// three of Addr's twelve patterns on 128x64, all twelve on 480x320.
void test_how_much_of_a_list_each_panel_shows() {
  const ScopeBar::Box oled = ScopeBar::popUp(
      1, contentTop(Panels::OLED), contentWidth(Panels::OLED), barTop(Panels::OLED), 7, 12, 6);
  TEST_ASSERT_EQUAL_UINT8(3, oled.rows);
  const ScopeBar::Box large =
      ScopeBar::popUp(1, contentTop(Panels::ST7796), contentWidth(Panels::ST7796),
                      barTop(Panels::ST7796), 400, 12, 6);
  TEST_ASSERT_EQUAL_UINT8(12, large.rows);
  TEST_ASSERT_TRUE(large.x + large.width <= 479);  // moved left from the last cell
  // The window over the options follows the highlight as the bar's does.
  TEST_ASSERT_EQUAL_UINT8(9, ScopeBar::firstShown(0, 11, oled.rows, 12));
}

// A notification takes the bar's band on every panel: the footer, or the
// band at the foot of the content area (SignalOscilloscope::_barTop()). While
// one shows, a stale bar waits for it to go - drawn, it would paint over the
// notice, which before 1.8.0 it did one pass after the notice was sent - and
// is drawn when it has gone.
void test_a_notification_keeps_the_band_until_it_goes() {
  for (uint8_t p = 0; p < Panels::COUNT; p++) {
    const Panels::Panel& panel = Panels::ALL[p];
    const uint16_t footer = Panels::chromeOf(panel).footerHeight;
    const uint16_t barHeight = footer > 0 ? footer : Panels::overlayHeight(panel);
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(Panels::overlayHeight(panel), barHeight, panel.name);
    TEST_ASSERT_FALSE_MESSAGE(ScopeBar::drawnNow(true, true), panel.name);
  }
  TEST_ASSERT_TRUE(ScopeBar::drawnNow(true, false));
  TEST_ASSERT_FALSE(ScopeBar::drawnNow(false, false));
  TEST_ASSERT_FALSE(ScopeBar::drawnNow(false, true));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_each_panel_shows_as_many_cells_as_fit);
  RUN_TEST(test_the_cells_fill_the_bar_and_hold_their_texts);
  RUN_TEST(test_the_window_follows_the_highlight);
  RUN_TEST(test_the_highlight_skips_greyed_cells_and_does_not_wrap);
  RUN_TEST(test_a_greyed_highlight_settles_on_a_cell_that_is_not);
  RUN_TEST(test_a_pop_up_stays_in_the_content_area_above_the_bar);
  RUN_TEST(test_how_much_of_a_list_each_panel_shows);
  RUN_TEST(test_a_notification_keeps_the_band_until_it_goes);
  return UNITY_END();
}
