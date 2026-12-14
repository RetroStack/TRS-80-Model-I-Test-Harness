// The view of the video mirror (M1TestHarness/MirrorView.h): how much of the
// Model I's 64 x 16 screen a display shows, and where the buttons can move
// that view, on the areas the pinned library lays out on each panel.
#include <stdint.h>
#include <stdio.h>
#include <unity.h>

#include "MirrorView.h"
#include "Panels.h"

void setUp() {}
void tearDown() {}

namespace {

// The view: the content area the pinned library lays out
// (test/support/Panels.h), less a padding of 3 pixels on each side
// (MIRROR_PADDING, ScreenMirror.cpp), which holds the bars.
Panels::Area viewOf(Panels::Index panel) {
  Panels::Area view = Panels::content(Panels::ALL[panel]);
  view.left = (uint16_t)(view.left + 3);
  view.top = (uint16_t)(view.top + 3);
  view.width = (uint16_t)(view.width - 6);
  view.height = (uint16_t)(view.height - 6);
  return view;
}

}  // namespace

void test_whole_characters_that_fit() {
  // 480 x 320 panel: a view of 472 x 244 pixels.
  const Panels::Area large = viewOf(Panels::ST7796);
  TEST_ASSERT_EQUAL_UINT16(472, large.width);
  TEST_ASSERT_EQUAL_UINT16(244, large.height);
  TEST_ASSERT_EQUAL_UINT8(78, MirrorView::visibleColumns(large.width));
  TEST_ASSERT_EQUAL_UINT8(20, MirrorView::visibleRows(large.height));
  // 320 x 240 panel: 312 x 164.
  const Panels::Area normal = viewOf(Panels::ST7789_320x240);
  TEST_ASSERT_EQUAL_UINT8(52, MirrorView::visibleColumns(normal.width));
  TEST_ASSERT_EQUAL_UINT8(13, MirrorView::visibleRows(normal.height));
  // 128 x 64 panel: 120 x 46.
  const Panels::Area oled = viewOf(Panels::OLED);
  TEST_ASSERT_EQUAL_UINT8(20, MirrorView::visibleColumns(oled.width));
  TEST_ASSERT_EQUAL_UINT8(3, MirrorView::visibleRows(oled.height));
  // A partly visible character does not count.
  TEST_ASSERT_EQUAL_UINT8(1, MirrorView::visibleColumns(11));
  TEST_ASSERT_EQUAL_UINT8(0, MirrorView::visibleRows(11));
}

void test_one_press_moves_far_on_a_large_display_and_less_on_a_small_one() {
  TEST_ASSERT_EQUAL_UINT8(15, MirrorView::columnStep(52));
  TEST_ASSERT_EQUAL_UINT8(15, MirrorView::columnStep(30));
  TEST_ASSERT_EQUAL_UINT8(10, MirrorView::columnStep(29));
  TEST_ASSERT_EQUAL_UINT8(10, MirrorView::rowStep(14));
  TEST_ASSERT_EQUAL_UINT8(10, MirrorView::rowStep(12));
  TEST_ASSERT_EQUAL_UINT8(3, MirrorView::rowStep(11));
}

void test_the_last_column_can_be_scrolled_into_view() {
  for (uint8_t visible = 1; visible <= 64; visible++) {
    const uint8_t maxOffset = MirrorView::maxColumnOffset(visible);
    // With the largest offset the view ends exactly at column 63.
    TEST_ASSERT_EQUAL_UINT8(MirrorView::COLUMNS, (uint8_t)(maxOffset + visible));
  }
  // A display wider than the screen does not scroll.
  TEST_ASSERT_EQUAL_UINT8(0, MirrorView::maxColumnOffset(79));
}

void test_the_bottom_row_can_be_scrolled_into_view() {
  // The vertical range used to end one row early: with 14 of 16 rows visible
  // the view could move down by one row, and row 15 was never shown.
  for (uint8_t visible = 1; visible <= 16; visible++) {
    const uint8_t maxOffset = MirrorView::maxRowOffset(visible);
    TEST_ASSERT_EQUAL_UINT8(MirrorView::ROWS, (uint8_t)(maxOffset + visible));
  }
  TEST_ASSERT_EQUAL_UINT8(2, MirrorView::maxRowOffset(14));
  // A display taller than the screen does not scroll.
  TEST_ASSERT_EQUAL_UINT8(0, MirrorView::maxRowOffset(20));
}

void test_a_box_is_centred_in_its_area() {
  // "Reading VRAM..." at text size 2 is 180 pixels wide and 16 high, centred
  // in the content area of the 480 x 320 panel: 478 x 250 from (1, 36).
  const Panels::Area area = Panels::content(Panels::ALL[Panels::ST7796]);
  TEST_ASSERT_EQUAL_INT16(150, MirrorView::centred(area.left, area.width, 180));
  TEST_ASSERT_EQUAL_INT16(153, MirrorView::centred(area.top, area.height, 16));
  TEST_ASSERT_EQUAL_INT16(0, MirrorView::centred(0, 180, 180));
}

void test_a_box_larger_than_its_area_starts_where_the_area_starts() {
  // In unsigned 16-bit arithmetic 126 - 180 is 65,482, and half of that put
  // the text 32,000 pixels to the right of a 128 pixel display.
  const Panels::Area oled = Panels::content(Panels::ALL[Panels::OLED]);
  TEST_ASSERT_EQUAL_UINT16(126, oled.width);
  TEST_ASSERT_EQUAL_INT16(1, MirrorView::centred(oled.left, oled.width, 180));
  TEST_ASSERT_EQUAL_INT16(20, MirrorView::centred(20, 8, 16));
}

void test_a_step_back_stops_at_the_start() {
  TEST_ASSERT_EQUAL_UINT8(5, MirrorView::stepBack(20, 15));
  TEST_ASSERT_EQUAL_UINT8(0, MirrorView::stepBack(15, 15));
  TEST_ASSERT_EQUAL_UINT8(0, MirrorView::stepBack(7, 15));
  TEST_ASSERT_EQUAL_UINT8(0, MirrorView::stepBack(0, 15));
}

void test_a_step_forward_stops_at_the_largest_offset() {
  TEST_ASSERT_EQUAL_UINT8(10, MirrorView::stepForward(0, 10, 12));
  TEST_ASSERT_EQUAL_UINT8(12, MirrorView::stepForward(10, 10, 12));
  TEST_ASSERT_EQUAL_UINT8(12, MirrorView::stepForward(12, 10, 12));
  // A range shorter than one step is still reached.
  TEST_ASSERT_EQUAL_UINT8(4, MirrorView::stepForward(0, 10, 4));
  // Nothing to scroll.
  TEST_ASSERT_EQUAL_UINT8(0, MirrorView::stepForward(0, 10, 0));
  // No wrap of the 8-bit sum.
  TEST_ASSERT_EQUAL_UINT8(250, MirrorView::stepForward(250, 15, 250));
}

void test_stepping_forward_and_back_stays_in_range() {
  for (uint8_t visible = 1; visible <= 64; visible++) {
    const uint8_t step = MirrorView::columnStep(visible);
    const uint8_t maxOffset = MirrorView::maxColumnOffset(visible);
    uint8_t offset = 0;
    for (uint8_t i = 0; i < 10; i++) {
      offset = MirrorView::stepForward(offset, step, maxOffset);
      TEST_ASSERT_TRUE(offset <= maxOffset);
    }
    TEST_ASSERT_EQUAL_UINT8(maxOffset, offset);
    for (uint8_t i = 0; i < 10; i++) {
      offset = MirrorView::stepBack(offset, step);
    }
    TEST_ASSERT_EQUAL_UINT8(0, offset);
  }
}

// ---------------------------------------------------------------------------
// Whether there is anything to scroll
// ---------------------------------------------------------------------------

void test_a_display_that_shows_all_of_the_screen_has_nothing_to_scroll() {
  TEST_ASSERT_TRUE(MirrorView::showsAll(384, 192));   // exactly 64 x 16 characters
  TEST_ASSERT_FALSE(MirrorView::showsAll(383, 192));  // one pixel short of the 64th column
  TEST_ASSERT_FALSE(MirrorView::showsAll(384, 191));
  // The 480 x 320 panel does; every other is narrower than 64 characters -
  // the 320 x 480 one too, which shows all 16 rows.
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    const Panels::Area view = viewOf((Panels::Index)i);
    TEST_ASSERT_EQUAL_MESSAGE(i == Panels::ST7796, MirrorView::showsAll(view.width, view.height),
                              Panels::ALL[i].name);
  }
  TEST_ASSERT_EQUAL_UINT8(33, MirrorView::visibleRows(viewOf(Panels::HX8357).height));
}

// ---------------------------------------------------------------------------
// The bars beside the view that show which part of the screen it is
// ---------------------------------------------------------------------------

// The track is the view's width or height (ScreenMirror::_drawBars()).
void test_the_bar_is_as_long_as_the_part_that_is_shown() {
  // 320 x 240: 52 of 64 columns on a track of 312 pixels: 253 pixels, from
  // the start.
  const Panels::Area view = viewOf(Panels::ST7789_320x240);
  TEST_ASSERT_EQUAL_UINT16(312, view.width);
  const MirrorView::Bar atStart = MirrorView::bar(view.width, MirrorView::COLUMNS, 52, 0);
  TEST_ASSERT_EQUAL_UINT16(0, atStart.start);
  TEST_ASSERT_EQUAL_UINT16(253, atStart.length);
  // 13 of 16 rows on 164 pixels: 133.
  TEST_ASSERT_EQUAL_UINT16(164, view.height);
  const MirrorView::Bar rows = MirrorView::bar(view.height, MirrorView::ROWS, 13, 0);
  TEST_ASSERT_EQUAL_UINT16(133, rows.length);
}

void test_the_bar_moves_with_the_view_and_ends_where_the_track_ends() {
  // Scrolled as far as it goes, the bar touches the end of its track.
  const uint8_t maxOffset = MirrorView::maxColumnOffset(52);  // 12
  const MirrorView::Bar atEnd = MirrorView::bar(312, MirrorView::COLUMNS, 52, maxOffset);
  TEST_ASSERT_EQUAL_UINT16(312, atEnd.start + atEnd.length);
  TEST_ASSERT_EQUAL_UINT16(253, atEnd.length);

  // In between it has moved in proportion: the 128 x 64 panel's view of
  // 120 pixels and 20 columns, moved by 10 of 64 columns.
  const MirrorView::Bar part = MirrorView::bar(120, MirrorView::COLUMNS, 20, 10);
  TEST_ASSERT_EQUAL_UINT16(18, part.start);
  TEST_ASSERT_EQUAL_UINT16(37, part.length);
}

void test_the_bar_never_leaves_its_track_and_never_vanishes() {
  // The width and the height of every panel's view, and a track shorter
  // than any.
  uint16_t tracks[2 * Panels::COUNT + 1];
  for (uint8_t i = 0; i < Panels::COUNT; i++) {
    tracks[2 * i] = viewOf((Panels::Index)i).width;
    tracks[2 * i + 1] = viewOf((Panels::Index)i).height;
  }
  tracks[2 * Panels::COUNT] = 4;
  for (uint8_t t = 0; t < sizeof(tracks) / sizeof(tracks[0]); t++) {
    char name[24];
    snprintf(name, sizeof(name), "a track of %u", (unsigned)tracks[t]);
    for (uint8_t visible = 1; visible <= MirrorView::COLUMNS; visible++) {
      const uint8_t maxOffset = MirrorView::maxColumnOffset(visible);
      for (uint8_t offset = 0; offset <= maxOffset; offset++) {
        const MirrorView::Bar b = MirrorView::bar(tracks[t], MirrorView::COLUMNS, visible, offset);
        TEST_ASSERT_GREATER_OR_EQUAL_UINT16_MESSAGE(2, b.length, name);  // two pixels show
        TEST_ASSERT_LESS_OR_EQUAL_UINT16_MESSAGE(tracks[t], b.start + b.length, name);
      }
    }
  }
  // All of it shown: the bar is the track.
  const MirrorView::Bar all = MirrorView::bar(312, MirrorView::COLUMNS, 79, 0);
  TEST_ASSERT_EQUAL_UINT16(0, all.start);
  TEST_ASSERT_EQUAL_UINT16(312, all.length);
}

// ---------------------------------------------------------------------------
// 32 characters to the line
// ---------------------------------------------------------------------------

void test_in_32_character_mode_every_second_column_is_shown_twice_as_wide() {
  // The Model I shows the even columns, each as wide as two.
  TEST_ASSERT_TRUE(MirrorView::isShown(0, true));
  TEST_ASSERT_FALSE(MirrorView::isShown(1, true));
  TEST_ASSERT_TRUE(MirrorView::isShown(2, true));
  TEST_ASSERT_TRUE(MirrorView::isShown(62, true));  // the last one: the right edge
  TEST_ASSERT_FALSE(MirrorView::isShown(63, true));
  TEST_ASSERT_EQUAL_UINT8(12, MirrorView::cellWidth(true));

  // With 64 to the line all of them, at the width of one.
  TEST_ASSERT_TRUE(MirrorView::isShown(1, false));
  TEST_ASSERT_TRUE(MirrorView::isShown(63, false));
  TEST_ASSERT_EQUAL_UINT8(6, MirrorView::cellWidth(false));

  // 32 wide cells take the room of 64: the view and its bars do not change
  // with the mode.
  TEST_ASSERT_EQUAL_UINT16(MirrorView::COLUMNS * MirrorView::cellWidth(false),
                           (MirrorView::COLUMNS / 2) * MirrorView::cellWidth(true));
}

// ---------------------------------------------------------------------------
// What a 128x64 mirror keeps of what it has drawn
// ---------------------------------------------------------------------------

namespace {

// The window ScreenMirror.h keeps on the 128x64 panels: as large as the
// panel less the padding of 3 pixels on each side allows.
const uint16_t OLED_WINDOW =
    (uint16_t)MirrorView::windowColumns(128 - 6) * MirrorView::windowRows(64 - 6);

// The test ScreenMirror::_updateNext() made before the window: the place of
// the cell on the display, from its column, row and the view.
bool drawnAsBefore(uint8_t column, uint8_t row, bool wide, uint8_t columnOffset, uint8_t rowOffset,
                   uint16_t width, uint16_t height) {
  const int16_t terminalX = (int16_t)((column - columnOffset) * MirrorView::CELL_WIDTH_PX);
  const int16_t terminalY = (int16_t)((row - rowOffset) * MirrorView::CELL_HEIGHT_PX);
  return MirrorView::isShown(column, wide) && terminalX >= -(int16_t)MirrorView::cellWidth(wide) &&
         terminalX < (int16_t)width && terminalY >= -(int16_t)MirrorView::CELL_HEIGHT_PX &&
         terminalY < (int16_t)height;
}

}  // namespace

void test_a_cell_is_drawn_where_the_mirror_drew_it_before() {
  const uint16_t sizes[][2] = {{0, 0}, {120, 46}, {122, 58}, {472, 244}, {312, 164}, {11, 11}};
  for (uint8_t s = 0; s < sizeof(sizes) / sizeof(sizes[0]); s++) {
    for (uint8_t wide = 0; wide < 2; wide++) {
      for (uint8_t columnOffset = 0; columnOffset < MirrorView::COLUMNS; columnOffset += 3) {
        for (uint8_t rowOffset = 0; rowOffset < MirrorView::ROWS; rowOffset++) {
          for (uint8_t row = 0; row < MirrorView::ROWS; row++) {
            for (uint8_t column = 0; column < MirrorView::COLUMNS; column++) {
              TEST_ASSERT_EQUAL(drawnAsBefore(column, row, wide, columnOffset, rowOffset,
                                              sizes[s][0], sizes[s][1]),
                                MirrorView::isDrawn(column, row, wide, columnOffset, rowOffset,
                                                    sizes[s][0], sizes[s][1]));
            }
          }
        }
      }
    }
  }
}

void test_every_cell_a_128x64_view_draws_has_a_place_of_its_own_in_the_window() {
  // The 128 x 64 panel's view (120 x 46), and the largest content area
  // the window is sized for.
  const uint16_t sizes[][2] = {{120, 46}, {122, 58}};
  TEST_ASSERT_EQUAL_UINT16(138, OLED_WINDOW);  // 23 x 6, of 1,024
  for (uint8_t s = 0; s < 2; s++) {
    const uint16_t width = sizes[s][0];
    const uint16_t height = sizes[s][1];
    const uint16_t cells =
        (uint16_t)MirrorView::windowColumns(width) * MirrorView::windowRows(height);
    TEST_ASSERT_TRUE(cells <= OLED_WINDOW);
    for (uint8_t wide = 0; wide < 2; wide++) {
      for (uint8_t columnOffset = 0; columnOffset < MirrorView::COLUMNS; columnOffset++) {
        for (uint8_t rowOffset = 0; rowOffset < MirrorView::ROWS; rowOffset++) {
          bool taken[OLED_WINDOW] = {};
          for (uint8_t row = 0; row < MirrorView::ROWS; row++) {
            for (uint8_t column = 0; column < MirrorView::COLUMNS; column++) {
              if (!MirrorView::isDrawn(column, row, wide, columnOffset, rowOffset, width, height)) {
                continue;
              }
              const uint16_t slot =
                  MirrorView::windowSlot(column, row, columnOffset, rowOffset, width);
              char name[64];
              snprintf(name, sizeof(name), "%ux%u, view at %u,%u, cell %u,%u", (unsigned)width,
                       (unsigned)height, (unsigned)columnOffset, (unsigned)rowOffset,
                       (unsigned)column, (unsigned)row);
              TEST_ASSERT_TRUE_MESSAGE(slot < cells, name);
              TEST_ASSERT_FALSE_MESSAGE(taken[slot], name);
              taken[slot] = true;
            }
          }
        }
      }
    }
  }
}

// The sweep of ScreenMirror::_updateNext(), with what was drawn kept for
// every character, as on the colour panels, and for the window only, as on
// the 128x64 ones: for every cell drawn, both draw it with the same
// character over the same one, in a redraw or not - so both write the same
// pixels - while the characters change, the view moves, the mode and the
// font change, as the buttons and the Model I make them.
void test_a_mirror_that_keeps_the_window_draws_what_one_that_keeps_everything_draws() {
  const uint16_t width = 120;  // the 128 x 64 panel's view
  const uint16_t height = 46;
  const int NO_REDRAW = -1;
  uint8_t video[1024] = {};
  uint8_t whole[1024] = {};
  uint8_t window[OLED_WINDOW] = {};
  uint16_t index = 0;
  uint8_t column = 0;
  uint8_t row = 0;
  uint8_t columnOffset = 0;
  uint8_t rowOffset = 0;
  bool wide = false;
  bool measured = false;  // the content area is measured at the first load
  int redrawIndex = NO_REDRAW;
  uint32_t seed = 12345;
  uint32_t drawnCells = 0;
  const uint8_t maxColumn = MirrorView::maxColumnOffset(MirrorView::visibleColumns(width));
  const uint8_t maxRow = MirrorView::maxRowOffset(MirrorView::visibleRows(height));
  for (uint32_t pass = 0; pass < 300000; pass++) {
    seed = seed * 1103515245u + 12345u;
    const uint32_t roll = (seed >> 8) % 1000;
    if (roll < 40) {
      video[(seed >> 12) % 1024] = (uint8_t)(seed >> 20);  // the Model I writes
    } else if (roll < 42 && measured) {                    // the view moves
      columnOffset = (uint8_t)((seed >> 12) % (maxColumn + 1));
      rowOffset = (uint8_t)((seed >> 18) % (maxRow + 1));
      redrawIndex = index;
    } else if (roll == 42) {  // 32 or 64 to the line
      wide = !wide;
      redrawIndex = index;
    } else if (roll == 43) {  // the font, or a notification drawn over the view
      redrawIndex = index;
    } else if (roll == 44 && !measured) {
      measured = true;  // and the area is cleared and drawn again
      redrawIndex = index;
    }
    const uint16_t w = measured ? width : 0;
    const uint16_t h = measured ? height : 0;
    // As _updateNext() did, with every character kept.
    const bool drawn = MirrorView::isDrawn(column, row, wide, columnOffset, rowOffset, w, h);
    bool wholeDraws = false;
    uint8_t wholePrevious = 0;
    if (redrawIndex != NO_REDRAW || video[index] != whole[index]) {
      wholeDraws = drawn;
      wholePrevious = whole[index];
      whole[index] = video[index];
    }
    // As it does on a 128x64 panel.
    bool windowDraws = false;
    uint8_t windowPrevious = 0;
    if (drawn) {
      uint8_t& kept = window[MirrorView::windowSlot(column, row, columnOffset, rowOffset, w)];
      if (redrawIndex != NO_REDRAW || video[index] != kept) {
        windowDraws = true;
        windowPrevious = kept;
        kept = video[index];
      }
    }
    TEST_ASSERT_EQUAL(wholeDraws, windowDraws);
    if (wholeDraws && redrawIndex == NO_REDRAW) {
      // Outside a redraw a pixel is written where the two characters differ.
      TEST_ASSERT_EQUAL_UINT8(wholePrevious, windowPrevious);
    }
    drawnCells += wholeDraws ? 1 : 0;
    index++;
    if (++column >= MirrorView::COLUMNS) {
      column = 0;
      row++;
    }
    if (row >= MirrorView::ROWS) {
      row = 0;
      index = 0;
    }
    if (index == redrawIndex) {
      redrawIndex = NO_REDRAW;
    }
  }
  TEST_ASSERT_GREATER_THAN_UINT32(10000, drawnCells);  // the walk drew, not nothing
}

// The first read refused - TEST* LOW while the Model I is off - leaves the
// refusal on blue. The first read that takes the bus after it draws the
// whole area again: drawing only the characters that changed put them on
// the blue, without the bars. One that follows a read is drawn as it
// changed: the picture was kept.
void test_the_first_read_after_a_refused_first_read_draws_the_whole_area() {
  TEST_ASSERT_TRUE(MirrorView::drawsAll(false, false, false));  // the first load measures
  TEST_ASSERT_TRUE(MirrorView::drawsAll(false, false, true));
  TEST_ASSERT_TRUE(MirrorView::drawsAll(true, false, true));
  TEST_ASSERT_FALSE(MirrorView::drawsAll(true, false, false));  // still refused
  TEST_ASSERT_FALSE(MirrorView::drawsAll(true, true, true));
}

// While TEST* reads LOW, or the target is an interface's outward connector,
// the first refusal is the only takeover: the mirror looks every reload
// interval whether TEST* has let go. A TEST* that stays HIGH is driven at
// every attempt, so they come ever further apart, up to eight seconds.
void test_attempts_while_test_stays_high_come_ever_further_apart() {
  TEST_ASSERT_EQUAL_UINT16(500, MirrorView::retryAfterMs(0));
  TEST_ASSERT_EQUAL_UINT16(500, MirrorView::retryAfterMs(1));
  TEST_ASSERT_EQUAL_UINT16(1000, MirrorView::retryAfterMs(2));
  TEST_ASSERT_EQUAL_UINT16(2000, MirrorView::retryAfterMs(3));
  TEST_ASSERT_EQUAL_UINT16(4000, MirrorView::retryAfterMs(4));
  TEST_ASSERT_EQUAL_UINT16(8000, MirrorView::retryAfterMs(5));
  TEST_ASSERT_EQUAL_UINT16(8000, MirrorView::retryAfterMs(6));
  TEST_ASSERT_EQUAL_UINT16(8000, MirrorView::retryAfterMs(255));
}

// A picture that could not be read again says so in the title, as a held
// one does; with nothing read, the area says why.
void test_a_picture_the_bus_was_refused_for_is_called_stale() {
  TEST_ASSERT_TRUE(MirrorView::titleOf(false, false, true) == MirrorView::Title::LIVE);
  TEST_ASSERT_TRUE(MirrorView::titleOf(false, true, true) == MirrorView::Title::STALE);
  TEST_ASSERT_TRUE(MirrorView::titleOf(false, true, false) == MirrorView::Title::LIVE);
  TEST_ASSERT_TRUE(MirrorView::titleOf(true, true, true) == MirrorView::Title::HELD);
  TEST_ASSERT_TRUE(MirrorView::titleOf(true, false, true) == MirrorView::Title::HELD);
}

// The bar that shows where the view is stands out from its track, on a
// colour panel and on a 1-bit one. The track's dark gray (luminance 64) is
// lit there as the bar is, so a track drawn whole was one even line: on a
// 1-bit panel only its two ends are drawn.
void test_the_bar_stands_out_from_its_track_on_every_panel() {
  for (uint8_t mono = 0; mono < 2; mono++) {
    if (MirrorView::trackDrawnWhole(mono != 0)) {
      const uint16_t track = mono ? Panels::onMono(MirrorView::TRACK_INK) : MirrorView::TRACK_INK;
      const uint16_t bar = mono ? Panels::onMono(MirrorView::BAR_INK) : MirrorView::BAR_INK;
      TEST_ASSERT_NOT_EQUAL_MESSAGE(bar, track, mono ? "1-bit panel" : "colour panel");
    }
  }
  TEST_ASSERT_TRUE(MirrorView::trackDrawnWhole(false));  // the gray track stays on colour panels
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_whole_characters_that_fit);
  RUN_TEST(test_one_press_moves_far_on_a_large_display_and_less_on_a_small_one);
  RUN_TEST(test_the_last_column_can_be_scrolled_into_view);
  RUN_TEST(test_the_bottom_row_can_be_scrolled_into_view);
  RUN_TEST(test_a_box_is_centred_in_its_area);
  RUN_TEST(test_a_box_larger_than_its_area_starts_where_the_area_starts);
  RUN_TEST(test_a_step_back_stops_at_the_start);
  RUN_TEST(test_a_step_forward_stops_at_the_largest_offset);
  RUN_TEST(test_stepping_forward_and_back_stays_in_range);
  RUN_TEST(test_a_display_that_shows_all_of_the_screen_has_nothing_to_scroll);
  RUN_TEST(test_the_bar_is_as_long_as_the_part_that_is_shown);
  RUN_TEST(test_the_bar_moves_with_the_view_and_ends_where_the_track_ends);
  RUN_TEST(test_the_bar_never_leaves_its_track_and_never_vanishes);
  RUN_TEST(test_in_32_character_mode_every_second_column_is_shown_twice_as_wide);
  RUN_TEST(test_a_cell_is_drawn_where_the_mirror_drew_it_before);
  RUN_TEST(test_every_cell_a_128x64_view_draws_has_a_place_of_its_own_in_the_window);
  RUN_TEST(test_a_mirror_that_keeps_the_window_draws_what_one_that_keeps_everything_draws);
  RUN_TEST(test_the_first_read_after_a_refused_first_read_draws_the_whole_area);
  RUN_TEST(test_attempts_while_test_stays_high_come_ever_further_apart);
  RUN_TEST(test_a_picture_the_bus_was_refused_for_is_called_stale);
  RUN_TEST(test_the_bar_stands_out_from_its_track_on_every_panel);
  return UNITY_END();
}
