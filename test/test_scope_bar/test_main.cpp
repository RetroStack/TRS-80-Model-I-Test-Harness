// The oscilloscope's soft-key bar (ScopeBar.h): which cells each panel
// shows, the window that follows the highlight, the highlight's moves, and
// the pop-up's box, on every display the firmware is built for.
#include <stdint.h>
#include <unity.h>

#include "ScopeBar.h"

void setUp() {}
void tearDown() {}

namespace {

// The cells of the bar: Hold, Clear, Log and the generator's 15 settings.
const uint8_t CELLS = 18;

// A display as the library lays it out (UITheme.h): the content area is the
// width less a pixel each side. A small one (128 pixels or less either way)
// has a header of 10 pixels, no footer and a progress bar of 2; the bar is
// shown there on demand in the band the library's notifications use, 12
// pixels at the bottom of the content area. Every other one has a footer of
// 20 pixels for the bar, a header of 34 (20 below 200 pixels high), a
// progress bar of 10 and 2 of padding.
struct Panel {
  uint16_t width;
  uint16_t height;
  uint8_t cells;  // what the bar shows
};

const Panel PANELS[] = {
    {128, 64, 1},   // SSD1306, SH1106
    {160, 128, 2},  // ST7735, rotated
    {240, 240, 3},  // ST7789 240x240
    {320, 170, 4},  // ST7789 320x170
    {320, 240, 4},  // ST7789 320x240, ILI9341
    {480, 320, 6},  // ST7796, HX8357
};
const uint8_t PANEL_COUNT = sizeof(PANELS) / sizeof(PANELS[0]);

bool isSmall(const Panel& panel) {
  return panel.width <= 128 || panel.height <= 128;
}

uint16_t contentWidth(const Panel& panel) {
  return (uint16_t)(panel.width - 2);
}

uint16_t contentTop(const Panel& panel) {
  return isSmall(panel) ? 10 : (panel.height < 200 ? 22 : 36);
}

// Where the pop-up may go down to: the top of the bar.
uint16_t barTop(const Panel& panel) {
  if (isSmall(panel)) {
    const uint16_t contentBottom = (uint16_t)(panel.height - 2);
    return (uint16_t)(contentBottom - 12);
  }
  return (uint16_t)(panel.height - 10 - 2 - 20);
}

const uint32_t ALL = 0x3FFFF;  // every one of the 18 cells

}  // namespace

void test_each_panel_shows_as_many_cells_as_fit() {
  for (uint8_t p = 0; p < PANEL_COUNT; p++) {
    TEST_ASSERT_EQUAL_UINT8(PANELS[p].cells, ScopeBar::cellsShown(contentWidth(PANELS[p]), CELLS));
  }
  // Never more than there are, never none.
  TEST_ASSERT_EQUAL_UINT8(3, ScopeBar::cellsShown(478, 3));
  TEST_ASSERT_EQUAL_UINT8(1, ScopeBar::cellsShown(20, CELLS));
}

// The cells share the room between the marks, fill it, and each has room for
// the longest text a cell has, "Addr Multi1".
void test_the_cells_fill_the_bar_and_hold_their_texts() {
  for (uint8_t p = 0; p < PANEL_COUNT; p++) {
    const uint16_t width = contentWidth(PANELS[p]);
    const uint8_t shown = ScopeBar::cellsShown(width, CELLS);
    const uint16_t cell = ScopeBar::cellWidth(width, shown);
    TEST_ASSERT_TRUE(ScopeBar::cellChars(cell) >= 11);
    const uint16_t lastEnd = (uint16_t)(ScopeBar::cellX(1, width, shown, 0, shown - 1) + cell);
    TEST_ASSERT_TRUE(lastEnd <= 1 + width - ScopeBar::MARK_WIDTH);
    TEST_ASSERT_TRUE(lastEnd + cell > 1 + width - ScopeBar::MARK_WIDTH);  // no room for another
    TEST_ASSERT_EQUAL_UINT16(1 + ScopeBar::MARK_WIDTH, ScopeBar::cellX(1, width, shown, 0, 0));
  }
}

// Walking the highlight from one end to the other and back: it is always
// shown, the window moves by at most one cell a step and never past the
// last cell, and the marks say whether there are more.
void test_the_window_follows_the_highlight() {
  for (uint8_t p = 0; p < PANEL_COUNT; p++) {
    const uint8_t shown = ScopeBar::cellsShown(contentWidth(PANELS[p]), CELLS);
    uint8_t first = 0;
    for (int pass = 0; pass < 2; pass++) {
      for (int i = 0; i < CELLS; i++) {
        const uint8_t selected = (uint8_t)(pass == 0 ? i : CELLS - 1 - i);
        const uint8_t next = ScopeBar::firstShown(first, selected, shown, CELLS);
        TEST_ASSERT_TRUE(selected >= next && selected < next + shown);
        TEST_ASSERT_TRUE(next + shown <= CELLS);
        TEST_ASSERT_TRUE(next + 1 >= first && first + 1 >= next);
        TEST_ASSERT_EQUAL(next > 0, ScopeBar::moreBefore(next));
        TEST_ASSERT_EQUAL(next + shown < CELLS, ScopeBar::moreAfter(next, shown, CELLS));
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
  for (uint8_t p = 0; p < PANEL_COUNT; p++) {
    const Panel& panel = PANELS[p];
    const uint16_t width = contentWidth(panel);
    const uint16_t top = contentTop(panel);
    const uint16_t bottom = barTop(panel);
    const uint8_t shown = ScopeBar::cellsShown(width, CELLS);
    for (uint8_t cell = 0; cell < shown; cell++) {
      const uint16_t anchor = ScopeBar::cellX(1, width, shown, 0, cell);
      for (uint8_t options = 2; options <= 12; options++) {
        for (uint8_t longest = 1; longest <= 6; longest++) {
          const ScopeBar::Box box =
              ScopeBar::popUp(1, top, width, bottom, anchor, options, longest);
          TEST_ASSERT_TRUE(box.x >= 1);
          TEST_ASSERT_TRUE(box.x + box.width <= 1 + width);
          TEST_ASSERT_TRUE(box.y >= top);
          TEST_ASSERT_TRUE(box.y + box.height <= bottom);
          TEST_ASSERT_TRUE(box.rows >= 1 && box.rows <= options);
          const uint16_t edges = 2 * (ScopeBar::FRAME + ScopeBar::PADDING);
          TEST_ASSERT_EQUAL_UINT16(box.rows * ScopeBar::ROW_HEIGHT + edges, box.height);
          if ((uint16_t)(options * ScopeBar::ROW_HEIGHT + edges) <= (uint16_t)(bottom - top)) {
            TEST_ASSERT_EQUAL_UINT8(options, box.rows);
          }
          const uint16_t lastRow = ScopeBar::rowY(box, (uint8_t)(box.rows - 1));
          TEST_ASSERT_TRUE(lastRow + ScopeBar::ROW_HEIGHT <= box.y + box.height);
        }
      }
    }
  }
}

// The small panels show part of a long list, and the larger ones all of it:
// three of Addr's twelve patterns on 128x64, all twelve on 480x320.
void test_how_much_of_a_list_each_panel_shows() {
  const ScopeBar::Box oled = ScopeBar::popUp(1, contentTop(PANELS[0]), contentWidth(PANELS[0]),
                                             barTop(PANELS[0]), 7, 12, 6);
  TEST_ASSERT_EQUAL_UINT8(3, oled.rows);
  const ScopeBar::Box large = ScopeBar::popUp(1, contentTop(PANELS[5]), contentWidth(PANELS[5]),
                                              barTop(PANELS[5]), 400, 12, 6);
  TEST_ASSERT_EQUAL_UINT8(12, large.rows);
  TEST_ASSERT_TRUE(large.x + large.width <= 479);  // moved left from the last cell
  // The window over the options follows the highlight as the bar's does.
  TEST_ASSERT_EQUAL_UINT8(9, ScopeBar::firstShown(0, 11, oled.rows, 12));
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
  return UNITY_END();
}
